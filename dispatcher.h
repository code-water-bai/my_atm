#pragma once
#include "message.h"

namespace messaging 
{

	struct close_queue{};

	class Dispatcher
	{
	private:
		queue* q_;
		bool chained_;
		Dispatcher(const Dispatcher&) = delete;
		Dispatcher& operator = (const Dispatcher&) = delete;

		template<typename dispatcher,
				typename msg,
				typename Func>
		friend class TemplateDispatcher;

		void wait_and_dispatch() {

			while (1)
			{
				auto msg = q_->wait_and_pop();
				dispatch(msg);
			}
		}

		bool dispatch(std::shared_ptr<Message> msg) {

			if (dynamic_cast<WrappedMessage< close_queue>*>(msg.get()))
			{
				throw close_queue();
			}
			return false;
		}


	public:
		Dispatcher(Dispatcher&& other):q_(other.q_),chained_(other.chained_){
			other.chained_ = true;
		}
		Dispatcher(queue* q):q_(q),chained_(false){}

		~Dispatcher() noexcept(false){
			if (!chained_) wait_and_dispatch();
		}

		template<typename dispatcher,typename msg,typename Func>
		TemplateDispatcher<dispatcher, msg, Func> handle(Func&& f, std::string info_msg)
		{
			return TemplateDispatcher<dispatcher, msg, Func>(q_, this, std::forward<Func>(f), info_msg);
		}


	};

	template<typename dispatcher,typename Msg,typename Func>
	class TemplateDispatcher
	{
	private:
		queue* q_;
		bool chained_;
		dispatcher* preDispatcher_;
		Func f_;
		std::string msg_;

		TemplateDispatcher(TemplateDispatcher const&) = delete;
		TemplateDispatcher& operator=(TemplateDispatcher const&) = delete;

		template<typename Dispatcher_, typename OtherMsg, typename OtherFunc>
		friend class TemplateDispatcher;

		void wait_and_dispatch()
		{
			for (;;)
			{
				auto msg = q_->wait_and_pop();
				
				if (dispatch(msg))
					break;
			}
		}

		bool dispatch(std::shared_ptr<Message> const& msg)
		{
			if (WrappedMessage<Msg>* wrapper =
				dynamic_cast<WrappedMessage<Msg>*>(msg.get()))
			{
				f_(wrapper->content_);
				return true;
			}

			else return preDispatcher_->dispatch(msg);
		}

	public:
		TemplateDispatcher(TemplateDispatcher&& other) :
			q_(other.q_), preDispatcher_(other.preDispatcher_), f_(std::move(other.f_)),
			chained_(other.chained_), msg_(other.msg_)
		{
			//std::cout << "TemplateDispatcher copy construct msg is " << _msg << std::endl;
			other.chained_ = true;
		}
		TemplateDispatcher(queue* q, dispatcher* prev, Func&& f, std::string msg) :
			q_(q), preDispatcher_(prev), f_(std::forward<Func>(f)), chained_(false), msg_(msg)
		{
			//std::cout << "TemplateDispatcher  construct msg is " << _msg << std::endl;
			prev->chained_ = true;
		}

		~TemplateDispatcher() noexcept(false)
		{
			if (!chained_)
			{
				wait_and_dispatch();
			}
			//std::cout << "~TemplateDispatcher  msg is " << _msg << std::endl;
		}

		template<typename OtherMsg, typename OtherFunc>
		TemplateDispatcher<TemplateDispatcher, OtherMsg, OtherFunc>
			handle(OtherFunc&& of, std::string  info_msg)
		{
			//std::cout << "TemplateDispatcher  handle msg is " << info_msg << std::endl;
			return TemplateDispatcher<
				TemplateDispatcher, OtherMsg, OtherFunc>(
					q_, this, std::forward<OtherFunc>(of), info_msg);
		}

	};


	class Sender
	{
		public:
			template<typename Msg>
			void send(const Msg& msg){
				if(q_) q_->push(msg);
			}
			Sender():q_(nullptr){}
			explicit Sender(queue* q):q_(q){}

		private:
			queue* q_;
	};

	class Receiver
	{
	public:
		operator Sender() {
			return Sender(&q_);
		 }

		Dispatcher wait() {
			return Dispatcher(&q_);
		}

	private:
		queue q_;
	};



}