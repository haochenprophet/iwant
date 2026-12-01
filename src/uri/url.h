#ifndef URL_H
#define URL_H

#include "uri.h"
#include "url_def.h"

// Legacy compatibility class.  RFC 3986 replaced the URL/URI split; Curl is
// kept so older iwant code that spells "url" still compiles.  New code should
// use Curi directly.
namespace n_url {

	class Curl : public Curi
	{
	public:
		string prefix;   // legacy mirror of Curi::scheme
		string domain;   // legacy mirror of Curi::host
		string port;     // legacy mirror of Curi::port (kept for old callers)
	public:
		Curl();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;
		int func(void *p = nullptr) override;
	};

} // namespace n_url
using namespace n_url;

#endif // URL_H
