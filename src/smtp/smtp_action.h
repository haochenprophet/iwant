#ifndef SMTP_ACTION_H
#define SMTP_ACTION_H

#include "bit/bits_def.h"
#include "action/action_type.h"

enum class SmtpAtcionClass
{
	none,
	mail,
	query,
};

enum class SmtpAtcion {
	none   = 0,
	send   = BIT0,
	verify = BIT1,
	help   = BIT2,
};

#define SMTP_SEND_HELP   "send <smtp-url> --from a@x --to b@y [--subject s] [--body b|--file f] [--user u --pass p] [--starttls] [--insecure]"
#define SMTP_VERIFY_HELP "verify <smtp-url> <address> [--user u --pass p] [--starttls] [--insecure]"
#define SMTP_HELP_HELP   "help"

#endif // SMTP_ACTION_H
