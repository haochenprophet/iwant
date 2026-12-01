#ifndef URI_ACTION_H
#define URI_ACTION_H

#include "bit/bits_def.h"
#include "action/action_type.h"

// URI command groups.  The table lives in uri_action.i; this header only
// carries the enum, the help strings and the row count macro.
enum class UriAtcionClass
{
	none,
	parse,
	transform,
	query,
};

// Every action value is a distinct BITn so that a future bit-mask dispatch
// (Object::deal_action) keeps working.  Aliases share the same bit.
enum class UriAtcion {
	none      = 0,
	parse     = BIT0,
	build     = BIT1,
	resolve   = BIT2,
	normalize = BIT3,
	encode    = BIT4,
	decode    = BIT5,
	query     = BIT6,
	valid     = BIT7,
	help      = BIT8,
};

#define URI_PARSE_HELP     "parse <uri>                         split a URI reference into components"
#define URI_BUILD_HELP     "build [--scheme s] [--userinfo u] [--host h] [--port p] [--path p] [--query q] [--fragment f]"
#define URI_RESOLVE_HELP   "resolve <base> <ref>                RFC 3986 section 5 reference resolution"
#define URI_NORMALIZE_HELP "normalize <uri>                     case/percent/dot-segment/default-port normalization"
#define URI_ENCODE_HELP    "encode <text> [--component path|query|fragment|userinfo|host] [--form]"
#define URI_DECODE_HELP    "decode <text> [--form]              decode percent-escapes, optionally '+' as space"
#define URI_QUERY_HELP     "query <uri> [key]                   list decoded query pairs or print one value"
#define URI_VALID_HELP     "valid <uri>                         exit 0 only for a syntactically valid URI reference"
#define URI_HELP_HELP      "help                                show this table"

#endif // URI_ACTION_H
