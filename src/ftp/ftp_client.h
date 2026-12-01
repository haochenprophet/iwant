#ifndef FTP_CLIENT_H
#define FTP_CLIENT_H

#include "socket/socket.h"

#include "object/object.h"
#include "ftp_reply.h"
#include "socket/socket_stream.h"

#include <string>

namespace n_ftp {

	class CftpClient : public Object
	{
	public:
		CnetStream ctrl;
		string host;
		int port;
		int timeout_ms;
		string user;
		string pass;
		bool trust_pasv_ip;
		bool insecure;
		string peer_ip;

	public:
		CftpClient();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int connect(const string &host, int port, int timeout_ms,
			bool implicit_tls, bool explicit_tls, bool insecure, string *err = nullptr);
		int login(const string &user, const string &pass, string *err = nullptr);
		int command(const string &line, CftpReply &reply, string *err = nullptr);
		int read_reply(CftpReply &reply, string *err = nullptr);

		int open_data(CnetStream &data, string *err = nullptr);
		int list(const string &path, bool names, string &out, string *err = nullptr);
		int retr(const string &path, const string &local_file, string *err = nullptr);
		int stor(const string &local_file, const string &path, string *err = nullptr);
		int dele(const string &path, string *err = nullptr);
		int mkd(const string &path, string *err = nullptr);
		int rmd(const string &path, string *err = nullptr);
		int cwd(const string &path, string *err = nullptr);
		int pwd(string &out, string *err = nullptr);
		int quit(string *err = nullptr);
		int quote(const string &line, CftpReply &reply, string *err = nullptr);

	private:
		int expect_transfer(const string &command_line, CnetStream &data,
			string *err = nullptr);
	};

} // namespace n_ftp
using namespace n_ftp;

#endif // FTP_CLIENT_H
