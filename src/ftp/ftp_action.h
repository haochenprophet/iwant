#ifndef FTP_ACTION_H
#define FTP_ACTION_H

#include "bit/bits_def.h"
#include "action/action_type.h"

enum class FtpAtcionClass
{
	none,
	transfer,
	manage,
};

enum class FtpAtcion {
	none    = 0,
	list    = BIT0,
	get     = BIT1,
	put     = BIT2,
	_delete = BIT3,
	mkdir   = BIT4,
	rmdir   = BIT5,
	pwd     = BIT6,
	cd      = BIT7,
	quote   = BIT8,
	help    = BIT9,
};

#define FTP_LIST_HELP  "list <ftp-url> [--tls] [--timeout ms] [--trust-pasv-ip]"
#define FTP_GET_HELP   "get <ftp-url> [local_file] [--tls] [--timeout ms]"
#define FTP_PUT_HELP   "put <ftp-url> <local_file> [--tls] [--timeout ms]"
#define FTP_DELETE_HELP "delete <ftp-url> [--tls] [--timeout ms]"
#define FTP_MKDIR_HELP "mkdir <ftp-url> [--tls] [--timeout ms]"
#define FTP_RMDIR_HELP "rmdir <ftp-url> [--tls] [--timeout ms]"
#define FTP_PWD_HELP   "pwd <ftp-url> [--tls] [--timeout ms]"
#define FTP_CD_HELP    "cd <ftp-url> [--tls] [--timeout ms]        CWD then PWD"
#define FTP_QUOTE_HELP "quote <ftp-url> <command> [--tls]          send a raw FTP command"
#define FTP_HELP_HELP  "help"

#endif // FTP_ACTION_H
