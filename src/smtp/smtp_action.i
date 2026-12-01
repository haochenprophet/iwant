#ifndef SMTP_ACTION_I
#define SMTP_ACTION_I

#include "smtp_action.h"

Action smtp_action[] = {
	{ (int)SmtpAtcionClass::mail,  (ACTION_T)SmtpAtcion::send,   EatcionRelation::equal, nullptr, (char *)"send",   (char *)SMTP_SEND_HELP },
	{ (int)SmtpAtcionClass::query, (ACTION_T)SmtpAtcion::verify, EatcionRelation::equal, nullptr, (char *)"verify", (char *)SMTP_VERIFY_HELP },
	{ (int)SmtpAtcionClass::query, (ACTION_T)SmtpAtcion::help,   EatcionRelation::equal, nullptr, (char *)"help",   (char *)SMTP_HELP_HELP },
	{ (int)SmtpAtcionClass::query, (ACTION_T)SmtpAtcion::help,   EatcionRelation::equal, nullptr, (char *)"--help", (char *)SMTP_HELP_HELP },
	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define SMTP_ACTION_COUNT (sizeof(smtp_action) / sizeof(Action))

#endif // SMTP_ACTION_I
