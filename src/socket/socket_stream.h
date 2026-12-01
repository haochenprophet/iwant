#ifndef SOCKET_STREAM_H
#define SOCKET_STREAM_H

#include "socket.h"

#include <string>

namespace n_socket {

	class CtlsStream;

	// Blocking TCP byte stream with an optional TLS upgrade.  All protocols in
	// http/ftp/smtp use this class; they never call socket(2) directly.
	//
	// Return convention for every method:
	//    0  success
	//    1  orderly EOF (recv_* only)
	//   -1  error or timeout; err receives a human-readable reason
	class CnetStream : public Csocket
	{
	public:
		SOCKET fd_;
		int timeout_ms_;
		bool connected_;
		bool listening_;
		CtlsStream *tls_;
		string pending_;      // plaintext bytes read but not consumed by recv_line
		string peer_ip_;
		int peer_port_;

	public:
		CnetStream();
		~CnetStream() override;
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int connect_tcp(const string &host, int port, int timeout_ms, string *err = nullptr);
		int listen_tcp(const string &bind_host, int port, int backlog, string *err = nullptr);
		int accept_tcp(CnetStream *out, int timeout_ms, string *err = nullptr);

		int send_all(const void *data, size_t size, string *err = nullptr);
		int send_text(const string &text, string *err = nullptr);
		int send_line(const string &line, string *err = nullptr);
		int recv_some(void *data, size_t capacity, size_t *got, string *err = nullptr);
		int recv_exact(void *data, size_t size, string *err = nullptr);
		int recv_line(string &line, size_t max_len, string *err = nullptr);
		int recv_until_close(string &out, size_t max_size, string *err = nullptr);

		int start_tls(const string &host, bool verify, string *err = nullptr);
		bool tls_active() const;
		int shutdown_write(string *err = nullptr);

		int set_timeout(int timeout_ms);
		int local_port();
		bool valid() const;
		void close();

		// Raw primitives used by CtlsStream; they bypass TLS on purpose.
		int raw_send(const void *data, size_t size, string *err = nullptr);
		int raw_recv(void *data, size_t capacity, size_t *got, string *err = nullptr);

	private:
		int fill_pending(string *err);
	};

} // namespace n_socket
using namespace n_socket;

#endif // SOCKET_STREAM_H
