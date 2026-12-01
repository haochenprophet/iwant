#include "socket_tls.h"
#include "socket_stream.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#if WINDOWS_OS
#ifndef IWANT_TLS_SCHANNEL
#define IWANT_TLS_SCHANNEL 1
#endif
#endif

#if LINUX_OS
#ifndef IWANT_TLS_OPENSSL
#define IWANT_TLS_OPENSSL 1
#endif
#endif

#if WINDOWS_OS && IWANT_TLS_SCHANNEL
#define SECURITY_WIN32 1
#include <windows.h>
#include <schannel.h>
#include <security.h>
#include <sspi.h>
#include <vector>
#if defined(_MSC_VER)
#pragma comment(lib, "secur32.lib")
#pragma comment(lib, "crypt32.lib")
#endif
#endif

#if LINUX_OS && IWANT_TLS_OPENSSL
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/x509v3.h>
#endif

namespace n_socket {

	static void tls_error(string *err, const string &text)
	{
		if (err) *err = text;
	}



#if WINDOWS_OS && IWANT_TLS_SCHANNEL

	struct SchannelImpl
	{
		CredHandle cred;
		CtxtHandle ctx;
		SecPkgContext_StreamSizes sizes;
		bool cred_valid;
		bool ctx_valid;
		string raw_pending;
		string plain_pending;
	};

	static string sec_status_text(SECURITY_STATUS status)
	{
		char buf[64];

		snprintf(buf, sizeof(buf), "schannel 0x%08lX", (unsigned long)status);
		return string(buf);
	}

	static int sec_raw_exact(CnetStream *io, void *data, size_t size, string *err)
	{
		unsigned char *out = (unsigned char *)data;
		size_t off = 0;

		while (off < size)
		{
			size_t got = 0;
			int rc = io->raw_recv(out + off, size - off, &got, err);
			if (rc != 0)
			{
				if (err && err->empty()) *err = "TLS peer closed during record read";
				return -1;
			}
			if (got == 0)
			{
				tls_error(err, "short TLS record");
				return -1;
			}
			off += got;
		}
		return 0;
	}

	static int sec_read_bytes(SchannelImpl *impl, CnetStream *io, void *data, size_t size,
		string *err);

	static int sec_read_token(SchannelImpl *impl, CnetStream *io, string &token, string *err)
	{
		unsigned char header[5];
		unsigned int len;

		token.clear();
		if (0 != sec_read_bytes(impl, io, header, sizeof(header), err)) return -1;
		if (header[0] < 20 || header[0] > 23)
		{
			tls_error(err, "unexpected TLS record type");
			return -1;
		}
		len = ((unsigned int)header[3] << 8) | (unsigned int)header[4];
		if (len > 18432)
		{
			tls_error(err, "TLS record too large");
			return -1;
		}
		token.assign((const char *)header, sizeof(header));
		if (len > 0)
		{
			string body;
			body.resize(len);
			if (0 != sec_read_bytes(impl, io, &body[0], len, err)) return -1;
			token += body;
		}
		return 0;
	}

	static int schannel_connect(CtlsStream *self, CnetStream *io, const string &host,
		bool verify, string *err)
	{
		SchannelImpl *impl = new SchannelImpl();
		SCHANNEL_CRED cred;
		TimeStamp expiry;
		SECURITY_STATUS status;
		DWORD flags = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT |
			ISC_REQ_CONFIDENTIALITY | ISC_REQ_EXTENDED_ERROR | ISC_REQ_STREAM |
			ISC_REQ_ALLOCATE_MEMORY;
		string input;
		int loop;

		memset((void *)impl, 0, sizeof(*impl));
		memset(&cred, 0, sizeof(cred));
		cred.dwVersion = SCHANNEL_CRED_VERSION;
		cred.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT;
#ifdef SCH_USE_STRONG_CRYPTO
		cred.dwFlags = SCH_USE_STRONG_CRYPTO;
#else
		cred.dwFlags = 0;
#endif
		if (!verify)
		{
			cred.dwFlags |= SCH_CRED_MANUAL_CRED_VALIDATION;
			flags |= ISC_REQ_MANUAL_CRED_VALIDATION;
		}

		status = AcquireCredentialsHandleA(nullptr, (SEC_CHAR *)UNISP_NAME_A,
			SECPKG_CRED_OUTBOUND, nullptr, &cred, nullptr, nullptr, &impl->cred, &expiry);
		if (status != SEC_E_OK)
		{
			delete impl;
			tls_error(err, string("AcquireCredentialsHandle failed: ") + sec_status_text(status));
			return -1;
		}
		impl->cred_valid = true;

		for (loop = 0; loop < 32; loop++)
		{
			SecBuffer inbuf[2];
			SecBuffer outbuf;
			SecBufferDesc indesc;
			SecBufferDesc outdesc;
			DWORD attrs = 0;

			memset(inbuf, 0, sizeof(inbuf));
			if (!input.empty())
			{
				inbuf[0].BufferType = SECBUFFER_TOKEN;
				inbuf[0].cbBuffer = (unsigned long)input.size();
				inbuf[0].pvBuffer = &input[0];
				inbuf[1].BufferType = SECBUFFER_EMPTY;
				indesc.ulVersion = SECBUFFER_VERSION;
				indesc.cBuffers = 2;
				indesc.pBuffers = inbuf;
			}
			outbuf.BufferType = SECBUFFER_TOKEN;
			outbuf.cbBuffer = 0;
			outbuf.pvBuffer = nullptr;
			outdesc.ulVersion = SECBUFFER_VERSION;
			outdesc.cBuffers = 1;
			outdesc.pBuffers = &outbuf;

			status = InitializeSecurityContextA(&impl->cred,
				impl->ctx_valid ? &impl->ctx : nullptr,
				(SEC_CHAR *)host.c_str(), flags, 0, SECURITY_NATIVE_DREP,
				input.empty() ? nullptr : &indesc, 0,
				impl->ctx_valid ? nullptr : &impl->ctx, &outdesc, &attrs, &expiry);
			if (!input.empty() && inbuf[1].BufferType == SECBUFFER_EXTRA &&
				inbuf[1].cbBuffer > 0)
			{
				// The SSP may consume only part of the token.  Keep the tail
				// for the next handshake/decrypt step instead of dropping it.
				impl->raw_pending.append((const char *)inbuf[1].pvBuffer, inbuf[1].cbBuffer);
			}
			if (status == SEC_I_CONTINUE_NEEDED || status == SEC_E_OK ||
				status == SEC_I_INCOMPLETE_CREDENTIALS)
			{
				impl->ctx_valid = true;
			}
			if (outbuf.pvBuffer)
			{
				int rc = io->raw_send(outbuf.pvBuffer, outbuf.cbBuffer, err);
				FreeContextBuffer(outbuf.pvBuffer);
				if (0 != rc)
				{
					FreeCredentialsHandle(&impl->cred);
					if (impl->ctx_valid) DeleteSecurityContext(&impl->ctx);
					delete impl;
					return -1;
				}
			}
			if (status == SEC_E_OK)
			{
				break;
			}
			if (status == SEC_I_CONTINUE_NEEDED)
			{
				if (0 != sec_read_token(impl, io, input, err))
				{
					FreeCredentialsHandle(&impl->cred);
					DeleteSecurityContext(&impl->ctx);
					delete impl;
					return -1;
				}
				continue;
			}
			if (status == SEC_E_INCOMPLETE_MESSAGE)
			{
				string more;
				if (0 != sec_read_token(impl, io, more, err))
				{
					FreeCredentialsHandle(&impl->cred);
					DeleteSecurityContext(&impl->ctx);
					delete impl;
					return -1;
				}
				input += more;
				continue;
			}
			if (status == SEC_I_INCOMPLETE_CREDENTIALS)
			{
				tls_error(err, "server requested a client certificate (not supported)");
			}
			else
			{
				tls_error(err, string("TLS handshake failed: ") + sec_status_text(status));
			}
			FreeCredentialsHandle(&impl->cred);
			if (impl->ctx_valid) DeleteSecurityContext(&impl->ctx);
			delete impl;
			return -1;
		}
		if (loop >= 32 || status != SEC_E_OK)
		{
			tls_error(err, "TLS handshake did not complete");
			FreeCredentialsHandle(&impl->cred);
			if (impl->ctx_valid) DeleteSecurityContext(&impl->ctx);
			delete impl;
			return -1;
		}
		status = QueryContextAttributes(&impl->ctx, SECPKG_ATTR_STREAM_SIZES, &impl->sizes);
		if (status != SEC_E_OK)
		{
			tls_error(err, string("QueryContextAttributes failed: ") + sec_status_text(status));
			FreeCredentialsHandle(&impl->cred);
			DeleteSecurityContext(&impl->ctx);
			delete impl;
			return -1;
		}
		self->impl_ = impl;
		return 0;
	}

	static int schannel_send(CtlsStream *self, const void *data, size_t size, string *err)
	{
		SchannelImpl *impl = (SchannelImpl *)self->impl_;
		const char *p = (const char *)data;
		size_t left = size;

		if (!impl || !impl->ctx_valid)
		{
			tls_error(err, "TLS is not connected");
			return -1;
		}
		while (left > 0)
		{
			size_t chunk = left > impl->sizes.cbMaximumMessage ? impl->sizes.cbMaximumMessage : left;
			size_t total = impl->sizes.cbHeader + chunk + impl->sizes.cbTrailer;
			std::vector<char> record(total);
			SecBuffer bufs[3];
			SecBufferDesc desc;
			SECURITY_STATUS status;

			memcpy(&record[impl->sizes.cbHeader], p, chunk);
			bufs[0].BufferType = SECBUFFER_STREAM_HEADER;
			bufs[0].cbBuffer = impl->sizes.cbHeader;
			bufs[0].pvBuffer = &record[0];
			bufs[1].BufferType = SECBUFFER_DATA;
			bufs[1].cbBuffer = (unsigned long)chunk;
			bufs[1].pvBuffer = &record[impl->sizes.cbHeader];
			bufs[2].BufferType = SECBUFFER_STREAM_TRAILER;
			bufs[2].cbBuffer = impl->sizes.cbTrailer;
			bufs[2].pvBuffer = &record[impl->sizes.cbHeader + chunk];
			desc.ulVersion = SECBUFFER_VERSION;
			desc.cBuffers = 3;
			desc.pBuffers = bufs;

			status = EncryptMessage(&impl->ctx, 0, &desc, 0);
			if (status != SEC_E_OK)
			{
				tls_error(err, string("EncryptMessage failed: ") + sec_status_text(status));
				return -1;
			}
			if (0 != self->io_->raw_send(&record[0], total, err)) return -1;
			p += chunk;
			left -= chunk;
		}
		return 0;
	}

	static int sec_read_bytes(SchannelImpl *impl, CnetStream *io, void *data, size_t size,
		string *err)
	{
		unsigned char *out = (unsigned char *)data;
		size_t off = 0;

		while (off < size)
		{
			if (!impl->raw_pending.empty())
			{
				size_t n = impl->raw_pending.size() < (size - off) ?
					impl->raw_pending.size() : (size - off);
				memcpy(out + off, impl->raw_pending.data(), n);
				impl->raw_pending.erase(0, n);
				off += n;
			}
			else
			{
				if (0 != sec_raw_exact(io, out + off, size - off, err)) return -1;
				off = size;
			}
		}
		return 0;
	}

	static int schannel_recv(CtlsStream *self, void *data, size_t capacity, size_t *got,
		string *err)
	{
		SchannelImpl *impl = (SchannelImpl *)self->impl_;
		unsigned char *out = (unsigned char *)data;

		if (got) *got = 0;
		if (!impl || !impl->ctx_valid)
		{
			tls_error(err, "TLS is not connected");
			return -1;
		}
		if (!impl->plain_pending.empty())
		{
			size_t n = impl->plain_pending.size() < capacity ? impl->plain_pending.size() : capacity;
			memcpy(out, impl->plain_pending.data(), n);
			impl->plain_pending.erase(0, n);
			if (got) *got = n;
			return 0;
		}
		for (;;)
		{
			unsigned char header[5];
			unsigned int len;
			string record;
			SecBuffer bufs[4];
			SecBufferDesc desc;
			SECURITY_STATUS status;
			unsigned long qop = 0;
			size_t i;

			if (0 != sec_read_bytes(impl, self->io_, header, sizeof(header), err)) return -1;
			if (header[0] < 20 || header[0] > 23)
			{
				tls_error(err, "unexpected TLS record type");
				return -1;
			}
			len = ((unsigned int)header[3] << 8) | (unsigned int)header[4];
			if (len > 18432)
			{
				tls_error(err, "TLS record too large");
				return -1;
			}
			record.assign((const char *)header, sizeof(header));
			if (len > 0)
			{
				string body;
				body.resize(len);
				if (0 != sec_read_bytes(impl, self->io_, &body[0], len, err)) return -1;
				record += body;
			}
			bufs[0].BufferType = SECBUFFER_DATA;
			bufs[0].cbBuffer = (unsigned long)record.size();
			bufs[0].pvBuffer = &record[0];
			bufs[1].BufferType = SECBUFFER_EMPTY;
			bufs[1].cbBuffer = 0;
			bufs[1].pvBuffer = nullptr;
			bufs[2].BufferType = SECBUFFER_EMPTY;
			bufs[2].cbBuffer = 0;
			bufs[2].pvBuffer = nullptr;
			bufs[3].BufferType = SECBUFFER_EMPTY;
			bufs[3].cbBuffer = 0;
			bufs[3].pvBuffer = nullptr;
			desc.ulVersion = SECBUFFER_VERSION;
			desc.cBuffers = 4;
			desc.pBuffers = bufs;

			status = DecryptMessage(&impl->ctx, &desc, 0, &qop);
			if (status == SEC_E_OK || status == SEC_I_CONTEXT_EXPIRED)
			{
				for (i = 0; i < 4; i++)
				{
					if (bufs[i].BufferType == SECBUFFER_DATA && bufs[i].cbBuffer > 0)
					{
						impl->plain_pending.append((const char *)bufs[i].pvBuffer, bufs[i].cbBuffer);
					}
					if (bufs[i].BufferType == SECBUFFER_EXTRA && bufs[i].cbBuffer > 0)
					{
						impl->raw_pending.append((const char *)bufs[i].pvBuffer, bufs[i].cbBuffer);
					}
				}
				if (status == SEC_I_CONTEXT_EXPIRED) return 1;
				if (!impl->plain_pending.empty())
				{
					size_t n = impl->plain_pending.size() < capacity ? impl->plain_pending.size() : capacity;
					memcpy(out, impl->plain_pending.data(), n);
					impl->plain_pending.erase(0, n);
					if (got) *got = n;
					return 0;
				}
				continue;
			}
			if (status == SEC_E_INCOMPLETE_MESSAGE)
			{
				continue;
			}
			if (status == SEC_I_RENEGOTIATE)
			{
				tls_error(err, "TLS renegotiation is not supported");
				return -1;
			}
			tls_error(err, string("DecryptMessage failed: ") + sec_status_text(status));
			return -1;
		}
	}

	static int schannel_shutdown(CtlsStream *self, string *err)
	{
		SchannelImpl *impl = (SchannelImpl *)self->impl_;
		SecBuffer buf;
		SecBufferDesc desc;
		SecBuffer out;
		SecBufferDesc outdesc;
		SECURITY_STATUS status;
		DWORD attrs = 0;
		TimeStamp expiry;

		if (!impl || !impl->ctx_valid) return 0;
		buf.BufferType = SECBUFFER_TOKEN;
		buf.cbBuffer = 0;
		buf.pvBuffer = nullptr;
		desc.ulVersion = SECBUFFER_VERSION;
		desc.cBuffers = 1;
		desc.pBuffers = &buf;
		status = ApplyControlToken(&impl->ctx, &desc);
		if (status == SEC_E_OK)
		{
			out.BufferType = SECBUFFER_TOKEN;
			out.cbBuffer = 0;
			out.pvBuffer = nullptr;
			outdesc.ulVersion = SECBUFFER_VERSION;
			outdesc.cBuffers = 1;
			outdesc.pBuffers = &out;
			status = InitializeSecurityContextA(&impl->cred, &impl->ctx, nullptr, 0, 0,
				SECURITY_NATIVE_DREP, nullptr, 0, nullptr, &outdesc, &attrs, &expiry);
			if (out.pvBuffer)
			{
				self->io_->raw_send(out.pvBuffer, out.cbBuffer, err);
				FreeContextBuffer(out.pvBuffer);
			}
		}
		return 0;
	}

	static void schannel_close(CtlsStream *self)
	{
		SchannelImpl *impl = (SchannelImpl *)self->impl_;

		if (!impl) return;
		if (impl->ctx_valid) DeleteSecurityContext(&impl->ctx);
		if (impl->cred_valid) FreeCredentialsHandle(&impl->cred);
		delete impl;
		self->impl_ = nullptr;
	}

#elif LINUX_OS && IWANT_TLS_OPENSSL

	struct OpenSslImpl
	{
		SSL_CTX *ctx;
		SSL *ssl;
	};

	static string openssl_error_text()
	{
		unsigned long code = ERR_get_error();
		char buf[256];

		if (code == 0) return string("unknown OpenSSL error");
		ERR_error_string_n(code, buf, sizeof(buf));
		return string(buf);
	}

	static int openssl_connect(CtlsStream *self, CnetStream *io, const string &host,
		bool verify, string *err)
	{
		OpenSslImpl *impl = new OpenSslImpl();
		X509_VERIFY_PARAM *param;

		memset((void *)impl, 0, sizeof(*impl));
		impl->ctx = SSL_CTX_new(TLS_client_method());
		if (!impl->ctx)
		{
			delete impl;
			tls_error(err, openssl_error_text());
			return -1;
		}
		if (verify)
		{
			SSL_CTX_set_verify(impl->ctx, SSL_VERIFY_PEER, nullptr);
			if (SSL_CTX_set_default_verify_paths(impl->ctx) != 1)
			{
				tls_error(err, string("cannot load system CA store: ") + openssl_error_text());
				SSL_CTX_free(impl->ctx);
				delete impl;
				return -1;
			}
		}
		else
		{
			SSL_CTX_set_verify(impl->ctx, SSL_VERIFY_NONE, nullptr);
		}
		impl->ssl = SSL_new(impl->ctx);
		if (!impl->ssl)
		{
			tls_error(err, openssl_error_text());
			SSL_CTX_free(impl->ctx);
			delete impl;
			return -1;
		}
		SSL_set_fd(impl->ssl, (int)io->fd_);
		SSL_set_tlsext_host_name(impl->ssl, host.c_str());
		param = SSL_get0_param(impl->ssl);
		X509_VERIFY_PARAM_set_hostflags(param, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
		X509_VERIFY_PARAM_set1_host(param, host.c_str(), 0);
		if (SSL_connect(impl->ssl) <= 0)
		{
			tls_error(err, string("TLS handshake failed: ") + openssl_error_text());
			SSL_free(impl->ssl);
			SSL_CTX_free(impl->ctx);
			delete impl;
			return -1;
		}
		if (verify && SSL_get_verify_result(impl->ssl) != X509_V_OK)
		{
			tls_error(err, string("certificate verify failed: ") +
				X509_verify_cert_error_string(SSL_get_verify_result(impl->ssl)));
			SSL_free(impl->ssl);
			SSL_CTX_free(impl->ctx);
			delete impl;
			return -1;
		}
		self->impl_ = impl;
		return 0;
	}

	static int openssl_send(CtlsStream *self, const void *data, size_t size, string *err)
	{
		OpenSslImpl *impl = (OpenSslImpl *)self->impl_;
		const char *p = (const char *)data;
		size_t left = size;

		if (!impl || !impl->ssl)
		{
			tls_error(err, "TLS is not connected");
			return -1;
		}
		while (left > 0)
		{
			int n = SSL_write(impl->ssl, p, (int)(left > 0x7FFFFFFF ? 0x7FFFFFFF : left));
			if (n <= 0)
			{
				tls_error(err, string("SSL_write failed: ") + openssl_error_text());
				return -1;
			}
			p += n;
			left -= (size_t)n;
		}
		return 0;
	}

	static int openssl_recv(CtlsStream *self, void *data, size_t capacity, size_t *got,
		string *err)
	{
		OpenSslImpl *impl = (OpenSslImpl *)self->impl_;
		int n;

		if (got) *got = 0;
		if (!impl || !impl->ssl)
		{
			tls_error(err, "TLS is not connected");
			return -1;
		}
		n = SSL_read(impl->ssl, data, (int)(capacity > 0x7FFFFFFF ? 0x7FFFFFFF : capacity));
		if (n > 0)
		{
			if (got) *got = (size_t)n;
			return 0;
		}
		{
			int e = SSL_get_error(impl->ssl, n);
			if (e == SSL_ERROR_ZERO_RETURN) return 1;
			if (e == SSL_ERROR_SYSCALL && n == 0) return 1;
			tls_error(err, string("SSL_read failed: ") + openssl_error_text());
			return -1;
		}
	}

	static int openssl_shutdown(CtlsStream *self, string *err)
	{
		OpenSslImpl *impl = (OpenSslImpl *)self->impl_;

		if (!impl || !impl->ssl) return 0;
		SSL_shutdown(impl->ssl);
		return 0;
	}

	static void openssl_close(CtlsStream *self)
	{
		OpenSslImpl *impl = (OpenSslImpl *)self->impl_;

		if (!impl) return;
		if (impl->ssl) SSL_free(impl->ssl);
		if (impl->ctx) SSL_CTX_free(impl->ctx);
		delete impl;
		self->impl_ = nullptr;
	}

#else

	// No TLS backend compiled in.  The message is explicit so callers do not
	// mistake a plaintext fallback for a working HTTPS connection.
	static int tls_none_connect(CtlsStream *self, CnetStream *io, const string &host,
		bool verify, string *err)
	{
		(void)self; (void)io; (void)host; (void)verify;
		tls_error(err, "TLS backend is not compiled in "
			"(Windows: -DIWANT_TLS_SCHANNEL=1; Linux: -DIWANT_TLS_OPENSSL=1)");
		return -1;
	}

	static int tls_none_send(CtlsStream *self, const void *data, size_t size, string *err)
	{
		(void)self; (void)data; (void)size;
		tls_error(err, "TLS backend is not compiled in");
		return -1;
	}

	static int tls_none_recv(CtlsStream *self, void *data, size_t capacity, size_t *got,
		string *err)
	{
		(void)self; (void)data; (void)capacity;
		if (got) *got = 0;
		tls_error(err, "TLS backend is not compiled in");
		return -1;
	}

	static int tls_none_shutdown(CtlsStream *self, string *err)
	{
		(void)self; (void)err;
		return 0;
	}

	static void tls_none_close(CtlsStream *self)
	{
		(void)self;
	}

#endif

	CtlsStream::CtlsStream()
	{
		this->impl_ = nullptr;
		this->io_ = nullptr;
		this->active_ = false;
		this->my_init();
	}

	CtlsStream::~CtlsStream()
	{
		this->close();
	}

	int CtlsStream::my_init(void *p)
	{
		this->name = "CtlsStream";
		this->alias = "tls_stream";
		return 0;
	}

	size_t CtlsStream::my_size()
	{
		return sizeof(CtlsStream);
	}

	int CtlsStream::connect(CnetStream *io, const string &host, bool verify, string *err)
	{
		string local_err;
		int rc;

		this->close();
		if (!io || !io->valid())
		{
			tls_error(err, "TLS needs a connected TCP stream");
			return -1;
		}
		this->io_ = io;
#if WINDOWS_OS && IWANT_TLS_SCHANNEL
		rc = schannel_connect(this, io, host, verify, &local_err);
#elif LINUX_OS && IWANT_TLS_OPENSSL
		rc = openssl_connect(this, io, host, verify, &local_err);
#else
		rc = tls_none_connect(this, io, host, verify, &local_err);
#endif
		if (rc != 0)
		{
			this->last_error_ = local_err;
			this->io_ = nullptr;
			if (err) *err = local_err;
			return -1;
		}
		this->active_ = true;
		return 0;
	}

	int CtlsStream::send_all(const void *data, size_t size, string *err)
	{
		if (!this->active_)
		{
			tls_error(err, "TLS is not connected");
			return -1;
		}
#if WINDOWS_OS && IWANT_TLS_SCHANNEL
		return schannel_send(this, data, size, err);
#elif LINUX_OS && IWANT_TLS_OPENSSL
		return openssl_send(this, data, size, err);
#else
		return tls_none_send(this, data, size, err);
#endif
	}

	int CtlsStream::recv_some(void *data, size_t capacity, size_t *got, string *err)
	{
		if (!this->active_)
		{
			tls_error(err, "TLS is not connected");
			return -1;
		}
#if WINDOWS_OS && IWANT_TLS_SCHANNEL
		return schannel_recv(this, data, capacity, got, err);
#elif LINUX_OS && IWANT_TLS_OPENSSL
		return openssl_recv(this, data, capacity, got, err);
#else
		return tls_none_recv(this, data, capacity, got, err);
#endif
	}

	int CtlsStream::shutdown(string *err)
	{
		if (!this->active_) return 0;
#if WINDOWS_OS && IWANT_TLS_SCHANNEL
		return schannel_shutdown(this, err);
#elif LINUX_OS && IWANT_TLS_OPENSSL
		return openssl_shutdown(this, err);
#else
		return tls_none_shutdown(this, err);
#endif
	}

	void CtlsStream::close()
	{
		if (this->impl_)
		{
#if WINDOWS_OS && IWANT_TLS_SCHANNEL
			schannel_close(this);
#elif LINUX_OS && IWANT_TLS_OPENSSL
			openssl_close(this);
#else
			tls_none_close(this);
#endif
		}
		this->active_ = false;
		this->io_ = nullptr;
	}

	bool CtlsStream::active() const
	{
		return this->active_;
	}

	string CtlsStream::last_error() const
	{
		return this->last_error_;
	}

} // namespace n_socket
