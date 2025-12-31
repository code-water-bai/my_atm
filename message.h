#pragma once

#include <mutex>
#include <memory>
#include <queue>
#include <condition_variable>

namespace messaging {

	struct Message {
		virtual ~Message(){}
	};

	template<typename T>
	struct WrappedMessage:public Message {
		T content_;
	explicit WrappedMessage(const T& val):content_(val){}
	};


	class queue {
	public:
		template<typename msg>
		void push(const msg& val) {
			std::lock_guard<std::mutex> lock(mutex_);
			queue_.push(std::make_shared< WrappedMessage<msg> >(val));
			cv_.notify_one();
		}

		std::shared_ptr<Message> wait_and_pop() {
			std::unique_lock<std::mutex> lock(mutex_);
			cv_.wait(lock, [&]() {return queue_.size(); });
			std::shared_ptr<Message> ptr = queue_.front();
			queue_.pop();
			lock.unlock();
			return ptr;
		}

	private:
		std::mutex mutex_;
		std::queue<std::shared_ptr<Message>> queue_;
		std::condition_variable cv_;
	};


}