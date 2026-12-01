#ifndef FTP_ACTION_I
#define FTP_ACTION_I

#include "ftp_action.h"

Action ftp_action[] = {
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::list,    EatcionRelation::equal, nullptr, (char *)"list",   (char *)FTP_LIST_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::list,    EatcionRelation::equal, nullptr, (char *)"ls",     (char *)FTP_LIST_HELP },
	{ (int)FtpAtcionClass::transfer, (ACTION_T)FtpAtcion::get,     EatcionRelation::equal, nullptr, (char *)"get",    (char *)FTP_GET_HELP },
	{ (int)FtpAtcionClass::transfer, (ACTION_T)FtpAtcion::put,     EatcionRelation::equal, nullptr, (char *)"put",    (char *)FTP_PUT_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::_delete, EatcionRelation::equal, nullptr, (char *)"delete", (char *)FTP_DELETE_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::_delete, EatcionRelation::equal, nullptr, (char *)"del",    (char *)FTP_DELETE_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::mkdir,   EatcionRelation::equal, nullptr, (char *)"mkdir",  (char *)FTP_MKDIR_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::rmdir,   EatcionRelation::equal, nullptr, (char *)"rmdir",  (char *)FTP_RMDIR_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::pwd,     EatcionRelation::equal, nullptr, (char *)"pwd",    (char *)FTP_PWD_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::cd,      EatcionRelation::equal, nullptr, (char *)"cd",     (char *)FTP_CD_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::quote,   EatcionRelation::equal, nullptr, (char *)"quote",  (char *)FTP_QUOTE_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::help,    EatcionRelation::equal, nullptr, (char *)"help",   (char *)FTP_HELP_HELP },
	{ (int)FtpAtcionClass::manage,   (ACTION_T)FtpAtcion::help,    EatcionRelation::equal, nullptr, (char *)"--help", (char *)FTP_HELP_HELP },
	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define FTP_ACTION_COUNT (sizeof(ftp_action) / sizeof(Action))

#endif // FTP_ACTION_I
