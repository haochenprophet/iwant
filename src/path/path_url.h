#ifndef PATH_URL_H
#define PATH_URL_H

#include "object/object.h"

#include <string>

// URL/URI <-> filesystem path bridge for the path package (round 5).
//
// The RFC 3986 parsing/encoding work stays in src/uri:
//   Curi        - scheme/authority/path/query/fragment parser (uri.h)
//   CuriCodec   - percent encoding/decoding for path/query/... (uri_codec.h)
// This worker only decides how the URI "path" component maps onto a Windows
// (drive / UNC) or POSIX filesystem path, and back.
namespace n_path {

	class CpathUrl : public Object
	{
	public:
		CpathUrl();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		static bool looks_like_url(const std::string &text);
		static std::string scheme_of(const std::string &url);
		static std::string authority_of(const std::string &url);
		static std::string path_of(const std::string &url, bool decoded = false);

		// Drop query and fragment, keep scheme://authority/path.
		static std::string strip_query_fragment(const std::string &url);

		// URL path component (still percent-encoded) -> filesystem path.
		static int url_path_to_fs_path(const std::string &url_path, bool windows,
			std::string &out, std::string *err = nullptr);
		// Filesystem path -> URL path component (percent-encoded, absolute only).
		static int fs_path_to_url_path(const std::string &fs_path, bool windows,
			std::string &out, std::string *err = nullptr);

		// Full file: URL conversions.
		static int file_url_to_fs_path(const std::string &url, bool windows,
			std::string &out, std::string *err = nullptr);
		static int fs_path_to_file_url(const std::string &fs_path, bool windows,
			std::string &out, std::string *err = nullptr);

		// RFC 3986 reference resolution (Curi::resolve), returns the built URL.
		static int resolve(const std::string &base, const std::string &ref,
			std::string &out, std::string *err = nullptr);

		// FTP (RFC 1738) path semantics.
		static std::string ftp_path_of(const std::string &url);
		static bool ftp_is_absolute(const std::string &path);
		static std::string ftp_normalize(const std::string &path);
		static std::string ftp_parent(const std::string &path);

		// HTTP origin-form path semantics (RFC 3986 remove_dot_segments).
		static std::string http_path_of(const std::string &url);
		static std::string http_normalize_path(const std::string &path);
		static std::string url_with_query(const std::string &url);

		// Encoded-slash policy: when keep_encoded_slash is true, "%2F" stays
		// literal text in the filesystem name instead of becoming a separator.
		static int url_path_to_fs_path_ex(const std::string &url_path, bool windows,
			bool keep_encoded_slash, std::string &out, std::string *err = nullptr);
	};

} // namespace n_path
using namespace n_path;

#endif // PATH_URL_H
