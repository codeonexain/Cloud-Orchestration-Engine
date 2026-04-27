#include "../../include/api_server.h"

#include "../../external/mongoose.h"
#include "../../include/task.h"
#include "../metrics/metrics_engine.h"
#include "../scheduler/priority_queue.h"
#include "../worker/worker_pool.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <random>
#include <string>
#include <thread>

namespace {
std::mutex ctx_mutex;
TaskPriorityQueue* g_queue = nullptr;
WorkerPool* g_pool = nullptr;
metrics_t* g_metrics = nullptr;
std::atomic<bool> g_running{false};
std::thread g_server_thread;
mg_mgr g_mgr{};
int g_port = 8080;
std::atomic<uint64_t> g_task_id_seed{10000};
std::mt19937 g_rng(std::random_device{}());

void synthetic_task(void* arg) {
    int delay_ms = 50;
    if (arg) {
        delay_ms = *static_cast<int*>(arg);
        delete static_cast<int*>(arg);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
}

void add_common_headers(mg_connection* c) {
    mg_printf(c, "Access-Control-Allow-Origin: *\r\n");
    mg_printf(c, "Access-Control-Allow-Headers: Content-Type\r\n");
    mg_printf(c, "Access-Control-Allow-Methods: GET,POST,OPTIONS\r\n");
}

void reply_json(mg_connection* c, int code, const std::string& body) {
    mg_printf(c, "HTTP/1.1 %d OK\r\n", code);
    mg_printf(c, "Content-Type: application/json\r\n");
    add_common_headers(c);
    mg_printf(c, "Content-Length: %d\r\n\r\n", static_cast<int>(body.size()));
    mg_send(c, body.data(), body.size());
}

void reply_text(mg_connection* c, int code, const std::string& body) {
    mg_printf(c, "HTTP/1.1 %d OK\r\n", code);
    mg_printf(c, "Content-Type: text/plain\r\n");
    add_common_headers(c);
    mg_printf(c, "Content-Length: %d\r\n\r\n", static_cast<int>(body.size()));
    mg_send(c, body.data(), body.size());
}

bool has_uri(mg_http_message* hm, const char* uri) { return mg_match(hm->uri, mg_str(uri), nullptr); }
bool is_method(mg_http_message* hm, const char* method) { return mg_strcmp(hm->method, mg_str(method)) == 0; }

void handle_request(mg_connection* c, mg_http_message* hm) {
    if (is_method(hm, "OPTIONS")) {
        reply_text(c, 204, "");
        return;
    }

    std::lock_guard<std::mutex> lock(ctx_mutex);
    if (!g_queue || !g_pool || !g_metrics) {
        reply_json(c, 503, "{\"error\":\"runtime context unavailable\"}");
        return;
    }

    if (is_method(hm, "GET") && has_uri(hm, "/health")) {
        const char* paused = g_pool->is_paused() ? "true" : "false";
        std::string body = std::string("{\"status\":\"ok\",\"schedulerPaused\":") + paused + "}";
        reply_json(c, 200, body);
        return;
    }

    if (is_method(hm, "GET") && has_uri(hm, "/metrics")) {
        const metrics_snapshot_t s = metrics_get_snapshot(g_metrics);
        char buf[512];
        snprintf(buf, sizeof(buf),
                 "{\"tasksStarted\":%llu,\"tasksCompleted\":%llu,\"tasksFailed\":%llu,"
                 "\"tasksTimedOut\":%llu,\"watchdogProactiveTimeouts\":%llu,"
                 "\"queueEnqueued\":%llu,\"queueDequeued\":%llu,"
                 "\"throughput\":%.3f,\"avgExecutionTimeMs\":%.3f,\"runtimeMs\":%llu}",
                 static_cast<unsigned long long>(s.tasks_started),
                 static_cast<unsigned long long>(s.tasks_completed),
                 static_cast<unsigned long long>(s.tasks_failed),
                 static_cast<unsigned long long>(s.tasks_timed_out),
                 static_cast<unsigned long long>(s.watchdog_proactive_timeouts),
                 static_cast<unsigned long long>(s.queue_enqueued),
                 static_cast<unsigned long long>(s.queue_dequeued),
                 s.throughput_tasks_per_sec,
                 s.avg_execution_time_ms,
                 static_cast<unsigned long long>(s.runtime_ms));
        reply_json(c, 200, buf);
        return;
    }

    if (is_method(hm, "GET") && has_uri(hm, "/queue")) {
        char buf[128];
        snprintf(buf, sizeof(buf), "{\"size\":%llu}", static_cast<unsigned long long>(g_queue->size()));
        reply_json(c, 200, buf);
        return;
    }

    if (is_method(hm, "GET") && has_uri(hm, "/workers")) {
        const int live = g_pool->get_live_workers();
        const int active = g_pool->get_active_workers();
        const int idle = g_pool->get_idle_workers();
        const int waiting = g_pool->get_workers_waiting_on_queue();
        char buf[256];
        snprintf(buf, sizeof(buf),
                 "{\"live\":%d,\"active\":%d,\"idle\":%d,\"waitingOnQueue\":%d,\"schedulerPaused\":%s}",
                 live, active, idle, waiting, g_pool->is_paused() ? "true" : "false");
        reply_json(c, 200, buf);
        return;
    }

    if (is_method(hm, "POST") && has_uri(hm, "/task")) {
        int priority = 5;
        int runtime_ms = 0;
        double value = 0;
        if (mg_json_get_num(hm->body, "$.priority", &value)) priority = static_cast<int>(value);
        if (mg_json_get_num(hm->body, "$.runtimeMs", &value)) runtime_ms = static_cast<int>(value);
        if (runtime_ms <= 0) {
            std::uniform_int_distribution<int> runtime_dist(2000, 30000);
            runtime_ms = runtime_dist(g_rng);
        }
        int timeout_ms = runtime_ms + 5000;
        if (mg_json_get_num(hm->body, "$.timeoutMs", &value)) timeout_ms = static_cast<int>(value);
        if (priority < 0) priority = 0;
        if (priority > 10) priority = 10;
        if (runtime_ms < 2000) runtime_ms = 2000;
        if (runtime_ms > 30000) runtime_ms = 30000;
        if (timeout_ms < runtime_ms + 1000) timeout_ms = runtime_ms + 1000;
        int* runtime_arg = new int(runtime_ms);
        task_t task{};
        const uint64_t id = g_task_id_seed.fetch_add(1);
        create_task(&task, id, priority, static_cast<uint64_t>(timeout_ms), synthetic_task, runtime_arg);
        g_queue->enqueue_task(task);
        char buf[128];
        snprintf(buf, sizeof(buf), "{\"accepted\":true,\"taskId\":%llu}",
                 static_cast<unsigned long long>(id));
        reply_json(c, 200, buf);
        return;
    }

    if (is_method(hm, "POST") && has_uri(hm, "/control/scale_up")) {
        const bool ok = g_pool->request_scale_up();
        reply_json(c, ok ? 200 : 409, ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"max workers reached\"}");
        return;
    }

    if (is_method(hm, "POST") && has_uri(hm, "/control/scale_down")) {
        const bool ok = g_pool->request_scale_down();
        reply_json(c, ok ? 200 : 409, ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"min workers reached\"}");
        return;
    }

    if (is_method(hm, "POST") && has_uri(hm, "/control/pause")) {
        g_pool->set_paused(true);
        reply_json(c, 200, "{\"ok\":true,\"schedulerPaused\":true}");
        return;
    }

    if (is_method(hm, "POST") && has_uri(hm, "/control/resume")) {
        g_pool->set_paused(false);
        reply_json(c, 200, "{\"ok\":true,\"schedulerPaused\":false}");
        return;
    }

    if (is_method(hm, "POST") && has_uri(hm, "/control/inject")) {
        int count = 10;
        double value = 0;
        if (mg_json_get_num(hm->body, "$.count", &value)) count = static_cast<int>(value);
        if (count < 1) count = 1;
        if (count > 100) count = 100;
        std::uniform_int_distribution<int> runtime_dist(2000, 30000);
        for (int i = 0; i < count; ++i) {
            const int runtime_ms = runtime_dist(g_rng);
            int* runtime_arg = new int(runtime_ms);
            task_t task{};
            const uint64_t id = g_task_id_seed.fetch_add(1);
            create_task(&task, id, 2 + (i % 9), static_cast<uint64_t>(runtime_ms + 5000), synthetic_task, runtime_arg);
            g_queue->enqueue_task(task);
        }
        char buf[128];
        snprintf(buf, sizeof(buf), "{\"ok\":true,\"injected\":%d}", count);
        reply_json(c, 200, buf);
        return;
    }

    reply_json(c, 404, "{\"error\":\"not found\"}");
}

void api_handler(mg_connection* c, int ev, void* ev_data) {
    if (ev == MG_EV_HTTP_MSG) {
        handle_request(c, static_cast<mg_http_message*>(ev_data));
    }
}

void server_loop() {
    mg_mgr_init(&g_mgr);
    char addr[64];
    snprintf(addr, sizeof(addr), "http://0.0.0.0:%d", g_port);
    mg_http_listen(&g_mgr, addr, api_handler, nullptr);
    while (g_running.load()) {
        mg_mgr_poll(&g_mgr, 50);
    }
    mg_mgr_free(&g_mgr);
}
}  // namespace

void api_server_set_context(TaskPriorityQueue* queue, WorkerPool* pool, void* metrics) {
    std::lock_guard<std::mutex> lock(ctx_mutex);
    g_queue = queue;
    g_pool = pool;
    g_metrics = static_cast<metrics_t*>(metrics);
}

extern "C" void api_server_start(int port) {
    if (g_running.exchange(true)) return;
    g_port = port;
    g_server_thread = std::thread(server_loop);
}

extern "C" void api_server_stop() {
    if (!g_running.exchange(false)) return;
    if (g_server_thread.joinable()) {
        g_server_thread.join();
    }
}
