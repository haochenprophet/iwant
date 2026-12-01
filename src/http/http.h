#ifndef HTTP_H
#define HTTP_H

#include "socket/socket.h"

#include "object/object.h"
#include "uri/uri.h"
#include "http_def.h"
#include "http_action.h"

#include <string>
#include <utility>
#include <vector>

namespace n_http {

	class Chttp : public Object
	{
	public:
		Curi uri;
		string version;

		// CLI parameter slots.  argv[2] is always the primary parameter.
		string s_url;
		string s_method;
		string s_body;
		string s_content_type;
		string s_output;
		string s_user;
		string s_bind;
		string s_doc_root;
		string s_parse_file;
		std::vector<std::pair<string, string> > v_headers;
		int timeout_ms;
		int max_redirects;
		int insecure;
		int include_headers;
		int fail_on_status;
		int once;
		int verbose;
		int port;
		int print_help;

	public:
		Chttp();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int do_get(void *p = nullptr);
		int do_head(void *p = nullptr);
		int do_post(void *p = nullptr);
		int do_put(void *p = nullptr);
		int do_delete(void *p = nullptr);
		int do_request(void *p = nullptr);
		int do_serve(void *p = nullptr);
		int do_parse(void *p = nullptr);
		int do_help(void *p = nullptr);

		int set_action_parameter(int argc, char *argv[]) override;
		int do_action(void *a = nullptr) override;
		int deal_cmd(int argc, char *argv[]) override;

	private:
		int run_method(const string &method);
		int print_response(const void *data, size_t size, bool head_only);
		int read_file(const string &path, string &out, size_t max_size);
		int write_file(const string &path, const string &data);
	};

} // namespace n_http
using namespace n_http;

#endif // HTTP_H
