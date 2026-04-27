#include "../../include/api_server.h"

#include "../../external/mongoose.h"
#include "../../include/task.h"
#include "../logging/logger.h"
#include "../metrics/metrics_engine.h"
#include "../scheduler/priority_queue.h"
#include "../worker/worker_pool.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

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

struct TaskRecord {
    uint64_t id = 0;
    std::string type;
    int priority = 0;
    int runtime_ms = 0;
    int timeout_ms = 0;
    std::string status = "queued";
    std::string result;
    uint64_t created_at_ms = 0;
    uint64_t started_at_ms = 0;
    uint64_t ended_at_ms = 0;
};

struct UserTaskArg {
    uint64_t id = 0;
    std::string type;
    int runtime_ms = 2000;
    int io_size_kb = 64;
    int cpu_iterations = 500000;
};

std::mutex g_records_mutex;
std::unordered_map<uint64_t, TaskRecord> g_records_by_id;
std::vector<uint64_t> g_record_order;
static constexpr size_t TASK_RECORD_CAPACITY = 400;

uint64_t now_ms() {
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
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

std::string uri_to_string(mg_str uri) { return std::string(uri.buf, uri.len); }

std::string read_json_string(mg_str body, const char* path) {
    char* value = mg_json_get_str(body, path);
    if (value) {
        std::string out(value);
        free(value);
        return out;
    }
    return "";
}

void emit_task_result_event(uint64_t id, const std::string& type, const std::string& status, const std::string& result) {
    event_t ev{};
    ev.type = EVENT_LOG_MESSAGE;
    ev.timestamp = now_ms();
    ev.id = id;
    snprintf(ev.data, EVENT_DATA_SIZE, "task_result type=%s status=%s result=%s", type.c_str(), status.c_str(), result.c_str());
    log_event_t(&ev);
}

void upsert_task_record(const TaskRecord& rec) {
    std::lock_guard<std::mutex> lock(g_records_mutex);
    const bool exists = g_records_by_id.find(rec.id) != g_records_by_id.end();
    g_records_by_id[rec.id] = rec;
    if (!exists) {
        g_record_order.push_back(rec.id);
        if (g_record_order.size() > TASK_RECORD_CAPACITY) {
            const uint64_t oldest = g_record_order.front();
            g_record_order.erase(g_record_order.begin());
            g_records_by_id.erase(oldest);
        }
    }
}

void update_task_record(uint64_t id, const std::string& status, const std::string& result, uint64_t started, uint64_t ended) {
    std::lock_guard<std::mutex> lock(g_records_mutex);
    auto it = g_records_by_id.find(id);
    if (it == g_records_by_id.end()) return;
    it->second.status = status;
    if (!result.empty()) it->second.result = result;
    if (started != 0) it->second.started_at_ms = started;
    if (ended != 0) it->second.ended_at_ms = ended;
}

std::string record_to_json(const TaskRecord& rec) {
    char buf[1024];
    snprintf(
        buf,
        sizeof(buf),
        "{\"taskId\":%llu,\"taskType\":\"%s\",\"priority\":%d,\"runtimeMs\":%d,"
        "\"timeoutMs\":%d,\"status\":\"%s\",\"result\":\"%s\",\"createdAtMs\":%llu,"
        "\"startedAtMs\":%llu,\"endedAtMs\":%llu}",
        static_cast<unsigned long long>(rec.id),
        rec.type.c_str(),
        rec.priority,
        rec.runtime_ms,
        rec.timeout_ms,
        rec.status.c_str(),
        rec.result.c_str(),
        static_cast<unsigned long long>(rec.created_at_ms),
        static_cast<unsigned long long>(rec.started_at_ms),
        static_cast<unsigned long long>(rec.ended_at_ms));
    return std::string(buf);
}

void registry_task_runner(void* raw) {
    std::unique_ptr<UserTaskArg> arg(static_cast<UserTaskArg*>(raw));
    if (!arg) return;
    const uint64_t started = now_ms();
    update_task_record(arg->id, "running", "", started, 0);

    bool ok = true;
    std::string result;
    if (arg->type == "sleep") {
        std::this_thread::sleep_for(std::chrono::milliseconds(arg->runtime_ms));
        result = "slept_" + std::to_string(arg->runtime_ms) + "ms";
    } else if (arg->type == "cpu_burst") {
        volatile uint64_t checksum = 0;
        for (int i = 0; i < arg->cpu_iterations; ++i) checksum += static_cast<uint64_t>((i * 17) ^ (i >> 1));
        std::this_thread::sleep_for(std::chrono::milliseconds(std::max(1, arg->runtime_ms / 5)));
        result = "cpu_iterations=" + std::to_string(arg->cpu_iterations) + ",checksum=" + std::to_string(checksum & 0xFFFF);
    } else if (arg->type == "io_sim") {
        std::this_thread::sleep_for(std::chrono::milliseconds(arg->runtime_ms));
        result = "io_simulated_kb=" + std::to_string(arg->io_size_kb);
    } else {
        ok = false;
        result = "unknown_task_type";
    }

    const uint64_t ended = now_ms();
    update_task_record(arg->id, ok ? "completed" : "failed", result, 0, ended);
    emit_task_result_event(arg->id, arg->type, ok ? "completed" : "failed", result);
}

bool build_task(
    mg_str body,
    uint64_t id,
    task_t* out_task,
    TaskRecord* out_record,
    std::string* out_error
) {
    std::string task_type = read_json_string(body, "$.taskType");
    if (task_type.empty()) {
        *out_error = "taskType is required (sleep | cpu_burst | io_sim)";
        return false;
    }

    int priority = 5;
    int runtime_ms = 0;
    int timeout_ms = 0;
    int cpu_iterations = 500000;
    int io_size_kb = 64;
    double value = 0;
    if (mg_json_get_num(body, "$.priority", &value)) priority = static_cast<int>(value);
    if (mg_json_get_num(body, "$.runtimeMs", &value)) runtime_ms = static_cast<int>(value);
    if (mg_json_get_num(body, "$.timeoutMs", &value)) timeout_ms = static_cast<int>(value);
    if (mg_json_get_num(body, "$.params.cpuIterations", &value)) cpu_iterations = static_cast<int>(value);
    if (mg_json_get_num(body, "$.params.ioSizeKb", &value)) io_size_kb = static_cast<int>(value);

    if (task_type != "sleep" && task_type != "cpu_burst" && task_type != "io_sim") {
        *out_error = "unsupported taskType. allowed: sleep,cpu_burst,io_sim";
        return false;
    }

    priority = std::clamp(priority, 0, 10);
    if (runtime_ms <= 0) {
        *out_error = "runtimeMs is required and must be positive (no server-generated runtimes)";
        return false;
    }
    if (runtime_ms > 3600000) {
        *out_error = "runtimeMs exceeds maximum (3600000 ms)";
        return false;
    }
    if (timeout_ms <= 0) {
        timeout_ms = runtime_ms + 5000;
    }
    if (timeout_ms < runtime_ms + 1000) {
        timeout_ms = runtime_ms + 1000;
    }
    if (task_type == "cpu_burst") cpu_iterations = std::clamp(cpu_iterations, 1000, 5000000);
    if (task_type == "io_sim") io_size_kb = std::clamp(io_size_kb, 1, 2048);

    auto* arg = new UserTaskArg();
    arg->id = id;
    arg->type = task_type;
    arg->runtime_ms = runtime_ms;
    arg->cpu_iterations = cpu_iterations;
    arg->io_size_kb = io_size_kb;
    create_task(out_task, id, priority, static_cast<uint64_t>(timeout_ms), registry_task_runner, arg);

    TaskRecord rec{};
    rec.id = id;
    rec.type = task_type;
    rec.priority = priority;
    rec.runtime_ms = runtime_ms;
    rec.timeout_ms = timeout_ms;
    rec.status = "queued";
    rec.created_at_ms = now_ms();
    *out_record = rec;
    return true;
}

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
        std::string body = std::string("{\"status\":\"ok\",\"schedulerPaused\":") + (g_pool->is_paused() ? "true" : "false") + "}";
        reply_json(c, 200, body);
        return;
    }

    if (is_method(hm, "GET") && has_uri(hm, "/metrics")) {
        const metrics_snapshot_t s = metrics_get_snapshot(g_metrics);
        char buf[512];
        snprintf(buf, sizeof(buf),
                 "{\"tasksStarted\":%llu,\"tasksCompleted\":%llu,\"tasksFailed\":%llu,"
                 "\"tasksTimedOut\":%llu,\"watchdogProactiveTimeouts\":%llu,"
                 "\"queueEnqueued\":%llu,\"queueDequeued\":%llu,\"throughput\":%.3f,"
                 "\"avgExecutionTimeMs\":%.3f,\"runtimeMs\":%llu}",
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
        char buf[256];
        snprintf(buf, sizeof(buf), "{\"live\":%d,\"active\":%d,\"idle\":%d,\"waitingOnQueue\":%d,\"schedulerPaused\":%s}",
                 g_pool->get_live_workers(), g_pool->get_active_workers(), g_pool->get_idle_workers(),
                 g_pool->get_workers_waiting_on_queue(), g_pool->is_paused() ? "true" : "false");
        reply_json(c, 200, buf);
        return;
    }

    const std::string uri = uri_to_string(hm->uri);
    if (is_method(hm, "GET") && uri.rfind("/task/", 0) == 0) {
        const std::string id_str = uri.substr(6);
        const uint64_t id = static_cast<uint64_t>(std::strtoull(id_str.c_str(), nullptr, 10));
        std::lock_guard<std::mutex> rec_lock(g_records_mutex);
        auto it = g_records_by_id.find(id);
        if (it == g_records_by_id.end()) {
            reply_json(c, 404, "{\"error\":\"task not found\"}");
            return;
        }
        reply_json(c, 200, record_to_json(it->second));
        return;
    }

    if (is_method(hm, "GET") && has_uri(hm, "/tasks")) {
        int limit = 20;
        double value = 0;
        if (mg_json_get_num(hm->query, "$.limit", &value)) limit = static_cast<int>(value);
        limit = std::clamp(limit, 1, 100);
        std::ostringstream out;
        out << "{\"tasks\":[";
        {
            std::lock_guard<std::mutex> rec_lock(g_records_mutex);
            int added = 0;
            for (auto it = g_record_order.rbegin(); it != g_record_order.rend() && added < limit; ++it, ++added) {
                auto rec_it = g_records_by_id.find(*it);
                if (rec_it == g_records_by_id.end()) continue;
                if (added > 0) out << ",";
                out << record_to_json(rec_it->second);
            }
        }
        out << "]}";
        reply_json(c, 200, out.str());
        return;
    }

    if (is_method(hm, "POST") && has_uri(hm, "/task")) {
        const uint64_t id = g_task_id_seed.fetch_add(1);
        task_t task{};
        TaskRecord rec{};
        std::string error;
        if (!build_task(hm->body, id, &task, &rec, &error)) {
            reply_json(c, 400, std::string("{\"accepted\":false,\"error\":\"") + error + "\"}");
            return;
        }
        upsert_task_record(rec);
        g_queue->enqueue_task(task);
        reply_json(c, 200, std::string("{\"accepted\":true,\"task\":") + record_to_json(rec) + "}");
        return;
    }

    if (is_method(hm, "POST") && has_uri(hm, "/control/inject")) {
        reply_json(
            c,
            410,
            "{\"error\":\"inject disabled\",\"detail\":\"Submit explicit workloads via POST /task with taskType and runtimeMs; no synthetic batch generation.\"}");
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

    reply_json(c, 404, "{\"error\":\"not found\"}");
}

void api_handler(mg_connection* c, int ev, void* ev_data) {
    if (ev == MG_EV_HTTP_MSG) handle_request(c, static_cast<mg_http_message*>(ev_data));
}

void server_loop() {
    mg_mgr_init(&g_mgr);
    char addr[64];
    snprintf(addr, sizeof(addr), "http://0.0.0.0:%d", g_port);
    mg_http_listen(&g_mgr, addr, api_handler, nullptr);
    while (g_running.load()) mg_mgr_poll(&g_mgr, 50);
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
    if (g_server_thread.joinable()) g_server_thread.join();
}
