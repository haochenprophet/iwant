#ifndef SMTP_H
#define SMTP_H

#include "socket/socket.h"

#include "object/object.h"
#include "uri/uri.h"
#include "smtp_action.h"
#include "smtp_client.h"

#include <string>
#include <utility>
#include <vector>

namespace n_smtp {

	class Csmtp : public Object
	{
	public:
		Curi uri;
		string s_server;
		string s_from;
		string s_subject;
		string s_body;
		string s_file;
		string s_user;
		string s_pass;
		string s_verify;
		std::vector<string> v_to;
		std::vector<std::pair<string, string> > v_headers;
		int timeout_ms;
		int starttls;
		int insecure;
		int verbose;
		int print_help;

	public:
		Csmtp();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int do_send(void *p = nullptr);
		int do_verify(void *p = nullptr);
		int do_help(void *p = nullptr);

		int set_action_parameter(int argc, char *argv[]) override;
		int do_action(void *a = nullptr) override;
		int deal_cmd(int argc, char *argv[]) override;

	private:
		int open_session(CsmtpClient &client, bool &implicit_tls, string *err);
		int read_file(const string &path, string &out, size_t max_size);
		int read_stdin(string &out, size_t max_size);
	};

} // namespace n_smtp
using namespace n_smtp;

#endif // SMTP_H
