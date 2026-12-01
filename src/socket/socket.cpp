#include "socket.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

namespace n_socket {

#if WINDOWS_OS
	static int g_wsa_started = 0;
#else
	static int g_wsa_started = 0; // kept for a symmetric API surface
#endif

	Csocket::Csocket()
	{
		this->my_init();
		Csocket::wsa_startup();
	}

	Csocket::~Csocket()
	{
	}

	int Csocket::my_init(void *p)
	{
		this->name = "Csocket";
		this->alias = "socket";
		return 0;
	}

	size_t Csocket::my_size()
	{
		return sizeof(Csocket);
	}

	int Csocket::wsa_startup()
	{
#if WINDOWS_OS
		WSADATA data;

		if (g_wsa_started) return 0;
		if (0 != WSAStartup(MAKEWORD(2, 2), &data))
		{
			return -1;
		}
		g_wsa_started = 1;
#endif
		return 0;
	}

	void Csocket::wsa_cleanup()
	{
#if WINDOWS_OS
		if (g_wsa_started)
		{
			WSACleanup();
			g_wsa_started = 0;
		}
#else
		g_wsa_started = 0;
#endif
	}

	string Csocket::error_text(int code)
	{
		char buf[128];

#if WINDOWS_OS
		snprintf(buf, sizeof(buf), "winsock error %d", code);
#else
		const char *s = strerror(code);
		snprintf(buf, sizeof(buf), "socket error %d: %s", code, s ? s : "unknown");
#endif
		return string(buf);
	}

	SOCKET Csocket::s_socket(int af, int type, int protocol)
	{
		return socket(af, type, protocol);
	}

	int Csocket::s_connect(SOCKET s, struct sockaddr *addr, int size)
	{
		return connect(s, addr, (socklen_t)size);
	}

	int Csocket::s_bind(SOCKET s, struct sockaddr *addr, int size)
	{
		return bind(s, addr, (socklen_t)size);
	}

	int Csocket::s_send(SOCKET s, const char *buf, int size, int flags)
	{
#if LINUX_OS
		if (flags == 0) flags = MSG_NOSIGNAL;
#endif
		return (int)send(s, buf, size, flags);
	}

	int Csocket::s_recv(SOCKET s, char *buf, int len, int flags)
	{
		return (int)recv(s, buf, len, flags);
	}

	int Csocket::s_listen(SOCKET s, int backlog)
	{
		return listen(s, backlog);
	}

	SOCKET Csocket::s_accept(SOCKET s, struct sockaddr *addr, int *io_size)
	{
		socklen_t len = io_size ? (socklen_t)*io_size : 0;
		SOCKET out = accept(s, addr, io_size ? &len : nullptr);

		if (io_size) *io_size = (int)len;
		return out;
	}

	int Csocket::s_shutdown(SOCKET s, int how)
	{
		return shutdown(s, how);
	}

	int Csocket::s_close(SOCKET s)
	{
		if (s == INVALID_SOCKET) return 0;
#if WINDOWS_OS
		return closesocket(s);
#else
		return close(s);
#endif
	}

	int Csocket::set_nonblocking(SOCKET s, bool on)
	{
#if WINDOWS_OS
		u_long mode = on ? 1 : 0;
		return ioctlsocket(s, FIONBIO, &mode);
#else
		int flags = fcntl(s, F_GETFL, 0);
		if (flags < 0) return -1;
		if (on) flags |= O_NONBLOCK;
		else flags &= ~O_NONBLOCK;
		return fcntl(s, F_SETFL, flags);
#endif
	}

	int Csocket::set_timeout(SOCKET s, int timeout_ms)
	{
		if (timeout_ms < 0) timeout_ms = 0;
#if WINDOWS_OS
		DWORD tv = (DWORD)timeout_ms;
		if (0 != setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv))) return -1;
		if (0 != setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&tv, sizeof(tv))) return -1;
#else
		struct timeval tv;
		tv.tv_sec = timeout_ms / 1000;
		tv.tv_usec = (timeout_ms % 1000) * 1000;
		if (0 != setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv))) return -1;
		if (0 != setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv))) return -1;
#endif
		return 0;
	}

	int Csocket::set_nodelay(SOCKET s)
	{
		int one = 1;
		return setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one));
	}

	int Csocket::set_reuseaddr(SOCKET s)
	{
		int one = 1;
#if WINDOWS_OS
		// SO_REUSEADDR on Windows lets another process steal the port;
		// exclusive-address-use is the safe server-side choice.
		return setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&one, sizeof(one));
#else
		return setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof(one));
#endif
	}

} // namespace n_socket
