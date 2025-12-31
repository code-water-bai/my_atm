#pragma once
#include "dispatcher.h"
#include "widthdraw_msg.h"
#include <functional>
#include "bank_machine.h"
#include "interface_machine.h"

class Atm
{
public:
	messaging::Sender get_sender()
	{
		return incoming;
	}
	void done()
	{
		get_sender().send(messaging::close_queue());
	}
	Atm(messaging::Sender bank_,
		messaging::Sender interface_hardware_) :
		bank(bank_), interface_hardware(interface_hardware_)
	{}

	void run()
	{
		state = &Atm::waiting_for_card;
		try
		{
			for (;;)
			{
				(this->*state)();
			}
		}
		catch (messaging::close_queue const&)
		{
		}
	}


private:
	messaging::Receiver incoming;
	messaging::Sender bank;
	messaging::Sender interface_hardware;
	void (Atm::* state)();
	std::string account;
	unsigned withdrawal_amount;
	std::string pin;

	Atm(Atm const&) = delete;
	Atm& operator=(Atm const&) = delete;

	void done_processing()
	{
		interface_hardware.send(eject_card());
		state = &Atm::waiting_for_card;
	}

	void process_withdrawal()
	{
		incoming.wait().handle<messaging::Dispatcher,withdraw_ok,
			std::function<void(withdraw_ok const& msg)>
			 >(
				[&](withdraw_ok const& msg)
				{
					interface_hardware.send(
						issue_money(withdrawal_amount));
					bank.send(
						withdrawal_processed(account, withdrawal_amount));
					state = &Atm::done_processing;
				}, "withdraw_ok").handle<withdraw_denied, std::function<void(withdraw_denied const& msg)>>(
					[&](withdraw_denied const& msg)
					{
						interface_hardware.send(display_insufficient_funds());
						state = &Atm::done_processing;
					}, "withdraw_denied").handle<cancel_pressed, std::function<void(cancel_pressed const& msg)>>(
						[&](cancel_pressed const& msg)
						{
							bank.send(
								cancel_withdrawal(account, withdrawal_amount));
							interface_hardware.send(
								display_withdrawal_cancelled());
							state = &Atm::done_processing;
						}, "cancel_pressed"
					);
	}

	void process_balance()
	{
		incoming.wait()
			.handle<messaging::Dispatcher,balance,
			std::function<void(balance const& msg)>
			>(
				[&](balance const& msg)
				{
					interface_hardware.send(display_balance(msg.amount));
					state = &Atm::wait_for_action;
				}, "balance"
			).handle < cancel_pressed, std::function<void(cancel_pressed const& msg) >>(
				[&](cancel_pressed const& msg)
				{
					state = &Atm::done_processing;
				}, "cancel_pressed"
			);
	}

	void wait_for_action()
	{
		interface_hardware.send(display_withdrawal_options());
		incoming.wait()
			.handle<messaging::Dispatcher,withdraw_pressed
			, std::function<void(withdraw_pressed const& msg)>
			>(
				[&](withdraw_pressed const& msg)
				{
					withdrawal_amount = msg.amount;
					bank.send(withdraw(account, msg.amount, incoming));
					state = &Atm::process_withdrawal;
				}, "withdraw_pressed"
			).handle < balance_pressed, std::function<void(balance_pressed const& msg) >>(
				[&](balance_pressed const& msg)
				{
					bank.send(get_balance(account, incoming));
					state = &Atm::process_balance;
				}, "balance_pressed"
			).handle<cancel_pressed, std::function<void(cancel_pressed const& msg) >>(
				[&](cancel_pressed const& msg)
				{
					state = &Atm::done_processing;
				}, "cancel_pressed"
			);
	}
	void verifying_pin()
	{
		incoming.wait()
			.handle<messaging::Dispatcher,pin_verified, 
			std::function<void(pin_verified const& msg)>
			>(
				[&](pin_verified const& msg)
				{
					state = &Atm::wait_for_action;
				}, "pin_verified"
			).handle<pin_incorrect, std::function<void(pin_incorrect const& msg)>>(
				[&](pin_incorrect const& msg)
				{
					interface_hardware.send(
						display_pin_incorrect_message());
					state = &Atm::done_processing;
				}, "pin_incorrect"
			).handle<cancel_pressed, std::function<void(cancel_pressed const& msg)>>(
				[&](cancel_pressed const& msg)
				{
					state = &Atm::done_processing;
				}, "cancel_pressed"
			);
	}

	void getting_pin()
	{
		incoming.wait().handle<	messaging::Dispatcher,digit_pressed, 
			std::function<void(digit_pressed const& msg)>
		>(
				[&](digit_pressed const& msg)
				{
					unsigned const pin_length = 6;
					pin += msg.digit;
					if (pin.length() == pin_length)
					{
						bank.send(verify_pin(account, pin, incoming));
						state = &Atm::verifying_pin;
					}
				}, "digit_pressed"
			).handle<clear_last_pressed, std::function<void(clear_last_pressed const& msg)>>(
				[&](clear_last_pressed const& msg)
				{
					if (!pin.empty())
					{
						pin.pop_back();
					}
				}, "clear_last_pressed"
			).handle<cancel_pressed, std::function<void(cancel_pressed const& msg)>>(
				[&](cancel_pressed const& msg)
				{
					state = &Atm::done_processing;
				}, "cancel_pressed"
			);
	}

	void waiting_for_card()
	{
		interface_hardware.send(display_enter_card());
		incoming.wait().handle<messaging::Dispatcher,card_inserted, 
			std::function<void(card_inserted const& msg)>
			>(
				[&](card_inserted const& msg)
				{
					account = msg.account;
					pin = "";
					interface_hardware.send(display_enter_pin());
					state = &Atm::getting_pin;
				}, "card_inserted"
			);
	}
};