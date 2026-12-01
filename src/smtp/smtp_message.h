#ifndef SMTP_MESSAGE_H
#define SMTP_MESSAGE_H

#include "object/object.h"

#include <string>
#include <utility>
#include <vector>

namespace n_smtp {

	// RFC 5322 message builder.  It owns header validation and CRLF/dot
	// handling; the SMTP client owns the envelope and the DATA state machine.
	class CsmtpMessage : public Object
	{
	public:
		string from;
		std::vector<string> to;
		string subject;
		string body;
		std::vector<std::pair<string, string> > headers;

	public:
		CsmtpMessage();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;
		void clear_all();

		int build(string &out, bool eight_bit, string *err = nullptr) const;
		static string normalize_crlf(const string &in);
		static string encode_subject(const string &subject);
		static string mailbox(const string &address);
		static string date_rfc5322();
		static string message_id();
		static bool valid_address(const string &address);
		static bool valid_header_value(const string &value);
	};

} // namespace n_smtp
using namespace n_smtp;

#endif // SMTP_MESSAGE_H
