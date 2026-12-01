#ifndef SOCKET_TLS_H
#define SOCKET_TLS_H

#include "socket.h"

#include <string>

namespace n_socket {

	class CnetStream;

	// TLS client transport.  Two backends:
	//   Windows: SChannel (secur32.dll), no external dependency
	//   Linux:   OpenSSL (libssl/libcrypto), compile with -DIWANT_TLS_OPENSSL=1
	// The object never owns the TCP socket; CnetStream owns both.
	class CtlsStream : public Object
	{
	public:
		void *impl_;
		CnetStream *io_;
		bool active_;
		string last_error_;

	public:
		CtlsStream();
		~CtlsStream() override;
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int connect(CnetStream *io, const string &host, bool verify, string *err = nullptr);
		int send_all(const void *data, size_t size, string *err = nullptr);
		int recv_some(void *data, size_t capacity, size_t *got, string *err = nullptr);
		int shutdown(string *err = nullptr);
		void close();
		bool active() const;
		string last_error() const;
	};

} // namespace n_socket
using namespace n_socket;

#endif // SOCKET_TLS_H
