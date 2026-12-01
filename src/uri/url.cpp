#include "url.h"

namespace n_url {

	Curl::Curl()
	{
		this->my_init();
	}

	int Curl::my_init(void *p)
	{
		this->name = "Curl";
		this->alias = "url";
		this->prefix.clear();
		this->domain.clear();
		this->port.clear();
		return 0;
	}

	size_t Curl::my_size()
	{
		return sizeof(Curl);
	}

	int Curl::func(void *p)
	{
		// Two-way sync between the legacy fields and the RFC 3986 model.
		if (!this->prefix.empty()) this->scheme = this->prefix;
		if (!this->domain.empty()) this->host = this->domain;
		if (!this->port.empty())
		{
			Curi::port = this->port;
			this->has_port = true;
		}
		this->has_scheme = !this->scheme.empty();
		this->has_authority = !this->host.empty() || !this->userinfo.empty() || !this->port.empty();
		this->has_userinfo = !this->userinfo.empty();
		if (!this->port.empty()) this->has_port = true;
		this->s_uri = this->build();
		return 0;
	}

} // namespace n_url
