#pragma once

#include "widthdraw_msg.h"
#include "dispatcher.h"
#include <functional>
#include <iostream>

class BankMachine {
private:
	messaging::Receiver incoming;
	unsigned balance;
public:
	BankMachine() :
		balance(199)
	{}
	messaging::Sender get_sender()
	{
		return incoming;
	}
	void done()
	{
		get_sender().send(messaging::close_queue());
	}
	void run()
	{
		try
		{
			incoming.wait().handle< messaging::Dispatcher, verify_pin ,
				std::function<void(const verify_pin&)> >(
					[&](const verify_pin& msg)
					{
						if (msg.pin == "521024")
						{
							msg.atm_queue.send(pin_verified());
						}
						else
						{
							msg.atm_queue.send(pin_incorrect());
						}
					},"verify_pin"
					).handle< withdraw,
				std::function<void(const withdraw&)> >(
					[&,this](const withdraw& msg)
					{
						if (this->balance > msg.amount)
						{
							msg.atm_queue.send(withdraw_ok());
							this->balance -= msg.amount;
						}

						else
						{
							msg.atm_queue.send(withdraw_denied());
						}

					},"withdraw"
				).handle<get_balance, std::function<void(get_balance const& msg)>>(
					[&](get_balance const& msg)
					{
						msg.atm_queue.send(::balance(balance));
					}, "get_balance"
				).handle<withdrawal_processed, std::function<void(withdrawal_processed const& msg)>>(
					[&](withdrawal_processed const& msg)
					{
						std::cout << "withdrawal_processed !!!" << std::endl;
					}, "withdrawal_processed").handle<cancel_withdrawal, std::function<void(cancel_withdrawal const& msg)>>(
						[&](cancel_withdrawal const& msg)
						{
							std::cout << "cancel withdraw !!!" << std::endl;
						}, "cancel_withdrawal"
					);

		}
		catch(messaging::close_queue const&)
		{
		}
	}
};