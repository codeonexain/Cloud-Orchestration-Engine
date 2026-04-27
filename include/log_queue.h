#pragma once
#include <queue>
#include <string>
#include <mutex>
#include <condition_variable>

class LogQueue {
public:
	explicit LogQueue(size_t max_size = 1024) : max_size_(max_size) {}

	// Returns true if pushed, false if full
	bool push(const std::string& msg) {
		std::unique_lock<std::mutex> lock(mutex_);
		if (queue_.size() >= max_size_) {
			// Drop log if full (non-blocking)
			return false;
		}
		queue_.push(msg);
		cond_.notify_one();
		return true;
	}

	// Pop a single log
	bool pop(std::string& msg) {
		std::unique_lock<std::mutex> lock(mutex_);
		cond_.wait(lock, [this]{ return !queue_.empty() || stop_; });
		if (queue_.empty()) return false;
		msg = std::move(queue_.front());
		queue_.pop();
		return true;
	}

	// Pop up to max_count logs into out. Returns number popped.
	size_t pop_batch(std::vector<std::string>& out, size_t max_count) {
		std::unique_lock<std::mutex> lock(mutex_);
		cond_.wait(lock, [this]{ return !queue_.empty() || stop_; });
		size_t count = 0;
		while (!queue_.empty() && count < max_count) {
			out.push_back(std::move(queue_.front()));
			queue_.pop();
			++count;
		}
		return count;
	}

	void stop() {
		std::lock_guard<std::mutex> lock(mutex_);
		stop_ = true;
		cond_.notify_all();
	}

	bool is_stopped() const {
		return stop_;
	}

private:
	std::queue<std::string> queue_;
	mutable std::mutex mutex_;
	std::condition_variable cond_;
	bool stop_ = false;
	size_t max_size_;
};
