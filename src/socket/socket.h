#ifndef SOCKET_H
#define SOCKET_H

#include <string>

#if WINDOWS_OS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#if defined(_MSC_VER)
#ifndef _SOCKLEN_T_DEFINED
typedef int socklen_t;
#define _SOCKLEN_T_DEFINED
#endif
#pragma comment(lib, "ws2_32.lib")
#endif
#endif

#if LINUX_OS
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
typedef int SOCKET;
#endif

#include "object/object.h"

#ifndef INVALID_SOCKET
#define INVALID_SOCKET (-1)
#endif

#ifndef SOCKET_ERROR
#define SOCKET_ERROR (-1)
#endif

#ifndef SD_RECEIVE
#define SD_RECEIVE 0
#endif
#ifndef SD_SEND
#define SD_SEND 1
#endif
#ifndef SD_BOTH
#define SD_BOTH 2
#endif

#ifndef BUF_SIZE
#define BUF_SIZE 0x1000
#endif

#define DEFAULT_PORT "66666"

namespace n_socket {

	// Low-level, cross-platform socket wrapper.  High-level TCP behavior lives
	// in CnetStream (socket_stream.h); TLS lives in CtlsStream (socket_tls.h).
	class Csocket : public Object
	{
	public:
		Csocket();
		~Csocket();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		// Idempotent WSAStartup on Windows; no-op on Linux.  Returns 0 on
		// success, -1 when Winsock cannot initialize.
		static int wsa_startup();
		static void wsa_cleanup();
		static string error_text(int code);

		SOCKET s_socket(int af, int type, int protocol = 0);
		int s_connect(SOCKET s, struct sockaddr *addr, int size);
		int s_bind(SOCKET s, struct sockaddr *addr, int size);
		int s_send(SOCKET s, const char *buf, int size, int flags = 0);
		int s_recv(SOCKET s, char *buf, int len, int flags = 0);
		int s_listen(SOCKET s, int backlog = SOMAXCONN);
		SOCKET s_accept(SOCKET s, struct sockaddr *addr = nullptr, int *io_size = nullptr);
		int s_shutdown(SOCKET s, int how = SD_BOTH);
		int s_close(SOCKET s);

		int set_nonblocking(SOCKET s, bool on);
		int set_timeout(SOCKET s, int timeout_ms);
		int set_nodelay(SOCKET s);
		int set_reuseaddr(SOCKET s);
	};

} // namespace n_socket
using namespace n_socket;

#endif // SOCKET_H
