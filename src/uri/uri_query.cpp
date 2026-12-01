#include "uri_query.h"

namespace n_uri {

	CuriQuery::CuriQuery()
	{
		this->my_init();
	}

	int CuriQuery::my_init(void *p)
	{
		this->name = "CuriQuery";
		this->alias = "uri_query";
		return 0;
	}

	size_t CuriQuery::my_size()
	{
		return sizeof(CuriQuery);
	}

	int CuriQuery::parse(const string &query, std::vector<std::pair<string, string> > &out,
		bool form, string *err)
	{
		return CuriCodec::split_query(query, out, true, form, err);
	}

	int CuriQuery::get(const string &query, const string &key, std::vector<string> &values,
		bool form, string *err)
	{
		std::vector<std::pair<string, string> > pairs;
		size_t i;

		values.clear();
		if (0 != parse(query, pairs, form, err)) return -1;
		for (i = 0; i < pairs.size(); i++)
		{
			if (pairs[i].first == key) values.push_back(pairs[i].second);
		}
		return (int)values.size();
	}

	int CuriQuery::set(const string &query, const string &key, const string &value,
		string &out, bool form)
	{
		std::vector<std::pair<string, string> > pairs;
		size_t i;
		bool replaced = false;

		if (0 != parse(query, pairs, form, nullptr)) return -1;
		for (i = 0; i < pairs.size(); i++)
		{
			if (pairs[i].first == key && !replaced)
			{
				pairs[i].second = value;
				replaced = true;
			}
		}
		if (!replaced) pairs.push_back(std::make_pair(key, value));
		out = CuriCodec::build_query(pairs, true, form);
		return 0;
	}

	int CuriQuery::remove(const string &query, const string &key, string &out, bool form)
	{
		std::vector<std::pair<string, string> > pairs;
		std::vector<std::pair<string, string> > kept;
		size_t i;

		if (0 != parse(query, pairs, form, nullptr)) return -1;
		for (i = 0; i < pairs.size(); i++)
		{
			if (pairs[i].first != key) kept.push_back(pairs[i]);
		}
		out = CuriCodec::build_query(kept, true, form);
		return 0;
	}

} // namespace n_uri
