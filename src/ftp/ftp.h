#ifndef FTP_H
#define FTP_H

#include "socket/socket.h"

#include "object/object.h"
#include "uri/uri.h"
#include "ftp_action.h"
#include "ftp_client.h"

#include <string>

namespace n_ftp {

	class Cftp : public Object
	{
	public:
		Curi uri;
		string s_url;
		string s_local;
		string s_command;
		string s_user;
		string s_pass;
		int timeout_ms;
		int tls;
		int insecure;
		int trust_pasv_ip;
		int print_help;

	public:
		Cftp();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int do_list(void *p = nullptr);
		int do_get(void *p = nullptr);
		int do_put(void *p = nullptr);
		int do_delete(void *p = nullptr);
		int do_mkdir(void *p = nullptr);
		int do_rmdir(void *p = nullptr);
		int do_pwd(void *p = nullptr);
		int do_cd(void *p = nullptr);
		int do_quote(void *p = nullptr);
		int do_help(void *p = nullptr);

		int set_action_parameter(int argc, char *argv[]) override;
		int do_action(void *a = nullptr) override;
		int deal_cmd(int argc, char *argv[]) override;

	private:
		int open_session(CftpClient &client, string &path, bool &ascii, string *err);
	};

} // namespace n_ftp
using namespace n_ftp;

#endif // FTP_H
