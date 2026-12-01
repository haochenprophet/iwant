#include "socket_stream.h"
#include "socket_tls.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

namespace n_socket {

	static void net_err(string *err, const string &text)
	{
		if (err) *err = text;
	}

	static int net_last_error()
	{
#if WINDOWS_OS
		return WSAGetLastError();
#else
		return errno;
#endif
	}

	static string net_gai_error(int code)
	{
#if WINDOWS_OS
		return string(gai_strerrorA(code));
#else
		return string(gai_strerror(code));
#endif
	}

	static bool net_would_block(int code)
	{
#if WINDOWS_OS
		return code == WSAEWOULDBLOCK || code == WSAEINPROGRESS;
#else
		return code == EINPROGRESS || code == EWOULDBLOCK || code == EAGAIN;
#endif
	}

	static bool net_interrupted(int code)
	{
#if WINDOWS_OS
		return code == WSAEINTR;
#else
		return code == EINTR;
#endif
	}

	static int net_wait_writable(SOCKET s, int timeout_ms)
	{
		fd_set wfds;
		struct timeval tv;
		struct timeval *ptv = nullptr;
		int rc;

		FD_ZERO(&wfds);
		FD_SET(s, &wfds);
		if (timeout_ms > 0)
		{
			tv.tv_sec = timeout_ms / 1000;
			tv.tv_usec = (timeout_ms % 1000) * 1000;
			ptv = &tv;
		}
#if WINDOWS_OS
		rc = select(0, nullptr, &wfds, nullptr, ptv);
#else
		rc = select((int)s + 1, nullptr, &wfds, nullptr, ptv);
#endif
		return rc;
	}

	static void net_store_peer(SOCKET s, string *ip, int *port)
	{
		struct sockaddr_storage addr;
		socklen_t len = sizeof(addr);
		char host[NI_MAXHOST];
		char serv[NI_MAXSERV];

		if (ip) ip->clear();
		if (port) *port = 0;
		if (getpeername(s, (struct sockaddr *)&addr, &len) != 0) return;
		if (getnameinfo((struct sockaddr *)&addr, len, host, sizeof(host), serv, sizeof(serv),
			NI_NUMERICHOST | NI_NUMERICSERV) != 0) return;
		if (ip) *ip = host;
		if (port) *port = atoi(serv);
	}

	CnetStream::CnetStream()
	{
		this->fd_ = INVALID_SOCKET;
		this->timeout_ms_ = 30000;
		this->connected_ = false;
		this->listening_ = false;
		this->tls_ = nullptr;
		this->peer_port_ = 0;
		this->my_init();
	}

	CnetStream::~CnetStream()
	{
		this->close();
	}

	int CnetStream::my_init(void *p)
	{
		this->name = "CnetStream";
		this->alias = "net_stream";
		return 0;
	}

	size_t CnetStream::my_size()
	{
		return sizeof(CnetStream);
	}

	int CnetStream::connect_tcp(const string &host, int port, int timeout_ms, string *err)
	{
		struct addrinfo hints;
		struct addrinfo *result = nullptr;
		struct addrinfo *ptr;
		char service[16];
		int rc;

		if (host.empty() || port <= 0 || port > 65535)
		{
			net_err(err, "invalid host or port");
			return -1;
		}
		this->close();
		this->timeout_ms_ = timeout_ms;
		snprintf(service, sizeof(service), "%d", port);
		memset(&hints, 0, sizeof(hints));
		hints.ai_family = AF_UNSPEC;
		hints.ai_socktype = SOCK_STREAM;
		hints.ai_protocol = IPPROTO_TCP;

		rc = getaddrinfo(host.c_str(), service, &hints, &result);
		if (rc != 0)
		{
			net_err(err, string("getaddrinfo failed: ") + net_gai_error(rc));
			return -1;
		}

		for (ptr = result; ptr != nullptr; ptr = ptr->ai_next)
		{
			SOCKET s = this->s_socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);
			int so_error = 0;
			socklen_t so_len = sizeof(so_error);

			if (s == INVALID_SOCKET) continue;
			this->set_nonblocking(s, true);
			rc = this->s_connect(s, ptr->ai_addr, (int)ptr->ai_addrlen);
			if (rc == SOCKET_ERROR)
			{
				int code = net_last_error();
				if (!net_would_block(code))
				{
					this->s_close(s);
					continue;
				}
				rc = net_wait_writable(s, timeout_ms);
				if (rc <= 0)
				{
					this->s_close(s);
					continue;
				}
				if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&so_error, &so_len) != 0 ||
					so_error != 0)
				{
					this->s_close(s);
					continue;
				}
			}
			this->set_nonblocking(s, false);
			this->Csocket::set_timeout(s, timeout_ms);
			this->set_nodelay(s);
			this->fd_ = s;
			this->connected_ = true;
			net_store_peer(s, &this->peer_ip_, &this->peer_port_);
			freeaddrinfo(result);
			return 0;
		}

		freeaddrinfo(result);
		net_err(err, string("connect failed: ") + this->error_text(net_last_error()));
		return -1;
	}

	int CnetStream::listen_tcp(const string &bind_host, int port, int backlog, string *err)
	{
		struct addrinfo hints;
		struct addrinfo *result = nullptr;
		struct addrinfo *ptr;
		char service[16];
		int rc;
		int last = 0;

		if (port < 0 || port > 65535)
		{
			net_err(err, "port out of range");
			return -1;
		}
		this->close();
		snprintf(service, sizeof(service), "%d", port);
		memset(&hints, 0, sizeof(hints));
		hints.ai_family = AF_UNSPEC;
		hints.ai_socktype = SOCK_STREAM;
		hints.ai_protocol = IPPROTO_TCP;
		hints.ai_flags = AI_PASSIVE;

		rc = getaddrinfo(bind_host.empty() ? nullptr : bind_host.c_str(), service, &hints, &result);
		if (rc != 0)
		{
			net_err(err, string("getaddrinfo failed: ") + net_gai_error(rc));
			return -1;
		}

		for (ptr = result; ptr != nullptr; ptr = ptr->ai_next)
		{
			SOCKET s = this->s_socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);
			if (s == INVALID_SOCKET) continue;
			this->set_reuseaddr(s);
			if (this->s_bind(s, ptr->ai_addr, (int)ptr->ai_addrlen) != 0)
			{
				last = net_last_error();
				this->s_close(s);
				continue;
			}
			if (this->s_listen(s, backlog) != 0)
			{
				last = net_last_error();
				this->s_close(s);
				continue;
			}
			this->fd_ = s;
			this->listening_ = true;
			freeaddrinfo(result);
			return 0;
		}

		freeaddrinfo(result);
		net_err(err, string("listen failed: ") + this->error_text(last));
		return -1;
	}

	int CnetStream::accept_tcp(CnetStream *out, int timeout_ms, string *err)
	{
		SOCKET client;
		struct sockaddr_storage addr;
		socklen_t len = sizeof(addr);

		if (!out || this->fd_ == INVALID_SOCKET)
		{
			net_err(err, "accept on invalid socket");
			return -1;
		}
		if (timeout_ms > 0)
		{
			fd_set rfds;
			struct timeval tv;
			int rc;

			FD_ZERO(&rfds);
			FD_SET(this->fd_, &rfds);
			tv.tv_sec = timeout_ms / 1000;
			tv.tv_usec = (timeout_ms % 1000) * 1000;
#if WINDOWS_OS
			rc = select(0, &rfds, nullptr, nullptr, &tv);
#else
			rc = select((int)this->fd_ + 1, &rfds, nullptr, nullptr, &tv);
#endif
			if (rc == 0)
			{
				net_err(err, "accept timeout");
				return -1;
			}
			if (rc < 0)
			{
				net_err(err, string("select failed: ") + this->error_text(net_last_error()));
				return -1;
			}
		}

		client = accept(this->fd_, (struct sockaddr *)&addr, &len);
		if (client == INVALID_SOCKET)
		{
			net_err(err, string("accept failed: ") + this->error_text(net_last_error()));
			return -1;
		}
		out->close();
		out->fd_ = client;
		out->connected_ = true;
		out->timeout_ms_ = timeout_ms;
		this->Csocket::set_timeout(client, timeout_ms);
		this->set_nodelay(client);
		net_store_peer(client, &out->peer_ip_, &out->peer_port_);
		return 0;
	}

	int CnetStream::send_all(const void *data, size_t size, string *err)
	{
		if (this->tls_ && this->tls_->active())
		{
			return this->tls_->send_all(data, size, err);
		}
		return this->raw_send(data, size, err);
	}

	int CnetStream::send_text(const string &text, string *err)
	{
		return this->send_all(text.data(), text.size(), err);
	}

	int CnetStream::send_line(const string &line, string *err)
	{
		string out = line;
		out += "\r\n";
		return this->send_all(out.data(), out.size(), err);
	}

	int CnetStream::raw_send(const void *data, size_t size, string *err)
	{
		const char *p = (const char *)data;
		size_t left = size;

		while (left > 0)
		{
			int chunk = (left > 0x7FFFFFFF) ? 0x7FFFFFFF : (int)left;
			int rc = this->s_send(this->fd_, p, chunk, 0);
			if (rc < 0)
			{
				int code = net_last_error();
				if (net_interrupted(code)) continue;
				net_err(err, string("send failed: ") + this->error_text(code));
				return -1;
			}
			if (rc == 0)
			{
				net_err(err, "send returned 0");
				return -1;
			}
			p += rc;
			left -= (size_t)rc;
		}
		return 0;
	}

	int CnetStream::recv_some(void *data, size_t capacity, size_t *got, string *err)
	{
		if (got) *got = 0;
		if (!this->pending_.empty())
		{
			size_t n = this->pending_.size() < capacity ? this->pending_.size() : capacity;
			memcpy(data, this->pending_.data(), n);
			this->pending_.erase(0, n);
			if (got) *got = n;
			return 0;
		}
		if (this->tls_ && this->tls_->active())
		{
			return this->tls_->recv_some(data, capacity, got, err);
		}
		return this->raw_recv(data, capacity, got, err);
	}

	int CnetStream::fill_pending(string *err)
	{
		char buf[4096];
		size_t got = 0;
		int rc;

		if (this->tls_ && this->tls_->active())
		{
			rc = this->tls_->recv_some(buf, sizeof(buf), &got, err);
		}
		else
		{
			rc = this->raw_recv(buf, sizeof(buf), &got, err);
		}
		if (rc == 0 && got > 0) this->pending_.append(buf, got);
		return rc;
	}

	int CnetStream::raw_recv(void *data, size_t capacity, size_t *got, string *err)
	{
		if (got) *got = 0;
		for (;;)
		{
			int chunk = (capacity > 0x7FFFFFFF) ? 0x7FFFFFFF : (int)capacity;
			int rc = this->s_recv(this->fd_, (char *)data, chunk, 0);
			if (rc > 0)
			{
				if (got) *got = (size_t)rc;
				return 0;
			}
			if (rc == 0) return 1;
			{
				int code = net_last_error();
				if (net_interrupted(code)) continue;
				net_err(err, string("recv failed: ") + this->error_text(code));
				return -1;
			}
		}
	}

	int CnetStream::recv_exact(void *data, size_t size, string *err)
	{
		char *p = (char *)data;
		size_t left = size;

		while (left > 0)
		{
			size_t got = 0;
			int rc = this->recv_some(p, left, &got, err);
			if (rc != 0) return rc;
			if (got == 0)
			{
				net_err(err, "short read");
				return -1;
			}
			p += got;
			left -= got;
		}
		return 0;
	}

	int CnetStream::recv_line(string &line, size_t max_len, string *err)
	{
		line.clear();
		for (;;)
		{
			size_t at = this->pending_.find('\n');
			if (at != string::npos)
			{
				line = this->pending_.substr(0, at);
				this->pending_.erase(0, at + 1);
				if (!line.empty() && line[line.size() - 1] == '\r')
				{
					line.erase(line.size() - 1);
				}
				if (line.size() > max_len)
				{
					net_err(err, "line too long");
					return -1;
				}
				return 0;
			}
			if (this->pending_.size() > max_len)
			{
				net_err(err, "line too long");
				return -1;
			}
			{
				int rc = this->fill_pending(err);
				if (rc == 1)
				{
					if (this->pending_.empty()) return 1;
					net_err(err, "unterminated line at EOF");
					return -1;
				}
				if (rc < 0) return -1;
			}
		}
	}

	int CnetStream::recv_until_close(string &out, size_t max_size, string *err)
	{
		out.clear();
		for (;;)
		{
			char buf[8192];
			size_t got = 0;
			int rc = this->recv_some(buf, sizeof(buf), &got, err);
			if (rc == 1) return 0;
			if (rc < 0) return -1;
			if (out.size() + got > max_size)
			{
				net_err(err, "response too large");
				return -1;
			}
			out.append(buf, got);
		}
	}

	int CnetStream::start_tls(const string &host, bool verify, string *err)
	{
		CtlsStream *tls;

		if (this->tls_ && this->tls_->active())
		{
			net_err(err, "TLS already active");
			return -1;
		}
		tls = new CtlsStream();
		if (0 != tls->connect(this, host, verify, err))
		{
			tls->close();
			delete tls;
			return -1;
		}
		this->tls_ = tls;
		return 0;
	}

	bool CnetStream::tls_active() const
	{
		return this->tls_ != nullptr && this->tls_->active();
	}

	int CnetStream::shutdown_write(string *err)
	{
		int rc = 0;

		if (this->tls_ && this->tls_->active())
		{
			rc = this->tls_->shutdown(err);
		}
		if (this->fd_ != INVALID_SOCKET && 0 != this->s_shutdown(this->fd_, SD_SEND))
		{
			int code = net_last_error();
			if (!net_would_block(code) && code != 0)
			{
				net_err(err, string("shutdown failed: ") + this->error_text(code));
				return -1;
			}
		}
		return rc;
	}

	int CnetStream::set_timeout(int timeout_ms)
	{
		this->timeout_ms_ = timeout_ms;
		if (this->fd_ == INVALID_SOCKET) return 0;
		return this->Csocket::set_timeout(this->fd_, timeout_ms);
	}

	int CnetStream::local_port()
	{
		struct sockaddr_storage addr;
		socklen_t len = sizeof(addr);

		if (this->fd_ == INVALID_SOCKET) return 0;
		if (getsockname(this->fd_, (struct sockaddr *)&addr, &len) != 0) return 0;
		if (addr.ss_family == AF_INET)
		{
			return ntohs(((struct sockaddr_in *)&addr)->sin_port);
		}
#if defined(AF_INET6)
		if (addr.ss_family == AF_INET6)
		{
			return ntohs(((struct sockaddr_in6 *)&addr)->sin6_port);
		}
#endif
		return 0;
	}

	bool CnetStream::valid() const
	{
		return this->fd_ != INVALID_SOCKET;
	}

	void CnetStream::close()
	{
		if (this->tls_)
		{
			this->tls_->close();
			delete this->tls_;
			this->tls_ = nullptr;
		}
		if (this->fd_ != INVALID_SOCKET)
		{
			this->s_close(this->fd_);
			this->fd_ = INVALID_SOCKET;
		}
		this->connected_ = false;
		this->listening_ = false;
		this->pending_.clear();
	}

} // namespace n_socket
