#ifndef SMTP_CLIENT_H
#define SMTP_CLIENT_H

#include "socket/socket.h"

#include "object/object.h"
#include "socket/socket_stream.h"
#include "smtp_message.h"

#include <string>
#include <vector>

namespace n_smtp {

	class CsmtpClient : public Object
	{
	public:
		CnetStream io;
		int timeout_ms;
		bool verbose;
		string host_;

	public:
		CsmtpClient();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int connect(const string &host, int port, bool implicit_tls, bool insecure,
			int timeout_ms, string *err = nullptr);
		int read_reply(int &code, std::vector<string> &lines, string *err = nullptr);
		int command(const string &line, int expect_code, string *err = nullptr);
		int ehlo(std::vector<string> &capabilities, string *err = nullptr);
		int auth(const string &user, const string &pass,
			const std::vector<string> &capabilities, string *err = nullptr);
		int starttls(bool insecure, string *err = nullptr);
		int send(const CsmtpMessage &message, string *err = nullptr);
		int verify(const string &address, string &out, string *err = nullptr);
		int quit(string *err = nullptr);

	private:
		int data(const string &message, string *err = nullptr);
	};

} // namespace n_smtp
using namespace n_smtp;

#endif // SMTP_CLIENT_H
