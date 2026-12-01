#include "ftp_reply.h"

#include <ctype.h>
#include <stdlib.h>

namespace n_ftp {

	CftpReply::CftpReply()
	{
		this->my_init();
	}

	int CftpReply::my_init(void *p)
	{
		this->name = "CftpReply";
		this->alias = "ftp_reply";
		this->code = 0;
		return 0;
	}

	size_t CftpReply::my_size()
	{
		return sizeof(CftpReply);
	}

	void CftpReply::clear_all()
	{
		this->code = 0;
		this->text.clear();
		this->lines.clear();
	}

	int CftpReply::parse_line(const string &line)
	{
		int code;

		if (line.size() < 3) return -1;
		if (!isdigit((unsigned char)line[0]) || !isdigit((unsigned char)line[1]) ||
			!isdigit((unsigned char)line[2])) return -1;
		code = (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
		this->code = code;
		if (line.size() > 4) this->text = line.substr(4);
		else this->text.clear();
		this->lines.push_back(line);
		return code;
	}

	bool CftpReply::positive() const
	{
		return this->code >= 200 && this->code < 300;
	}

	bool CftpReply::intermediate() const
	{
		return this->code >= 100 && this->code < 200;
	}

	bool CftpReply::negative() const
	{
		return this->code >= 400;
	}

} // namespace n_ftp
