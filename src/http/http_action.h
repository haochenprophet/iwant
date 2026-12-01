#ifndef HTTP_ACTION_H
#define HTTP_ACTION_H

#include "bit/bits_def.h"
#include "action/action_type.h"

enum class HttpAtcionClass
{
	none,
	request,
	server,
	parse,
};

// One bit per action; aliases reuse a bit.  The table is in http_action.i.
enum class HttpAtcion {
	none      = 0,
	get       = BIT0,
	head      = BIT1,
	post      = BIT2,
	put       = BIT3,
	_delete   = BIT4,
	request   = BIT5,
	serve     = BIT6,
	parse     = BIT7,
	help      = BIT8,
};

#define HTTP_GET_HELP     "get <url> [--output f] [--header 'K: V'] [--timeout ms] [--insecure] [--include] [--fail]"
#define HTTP_HEAD_HELP    "head <url> [--header 'K: V'] [--timeout ms] [--insecure]"
#define HTTP_POST_HELP    "post <url> <body> [--content-type t] [--header 'K: V'] [--output f]"
#define HTTP_PUT_HELP     "put <url> <body> [--content-type t] [--header 'K: V'] [--output f]"
#define HTTP_DELETE_HELP  "delete <url> [--header 'K: V'] [--timeout ms] [--insecure]"
#define HTTP_REQUEST_HELP "request <method> <url> [--data body] [--header 'K: V'] [--output f]"
#define HTTP_SERVE_HELP   "serve [doc_root] [--port 8080] [--once] [--bind 127.0.0.1]"
#define HTTP_PARSE_HELP   "parse <raw_file>                    parse a raw request/response message"
#define HTTP_HELP_HELP    "help                               show this table"

#endif // HTTP_ACTION_H
