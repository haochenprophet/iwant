#ifndef OBJECT_PAYLOAD_H
#define OBJECT_PAYLOAD_H

#include "object/object_json.h"
#include <string>
#include <list>

/*
 Round 012: object state -> payload JSON (argument version, no Object dependency).
 Only fields that are needed to rebuild an object are written:
   coord {x,y,z}, time {start,at,end}, action (ACTION_T as unsigned).
 Caches, pointers and container addresses are deliberately excluded.
*/

namespace n_object_payload {

	inline std::string payload_number(unsigned long long v)
	{
		char buf[32];
		snprintf(buf, sizeof(buf), "%llu", v);
		return std::string(buf);
	}

	struct PayloadState
	{
		double x;
		double y;
		double z;
		long long start;
		long long at;
		long long end;
		bool has_action;
		unsigned long long action;
		PayloadState() : x(0), y(0), z(0), start(0), at(0), end(0), has_action(false), action(0) {}
	};

	inline bool payload_parse(const std::string &text, PayloadState &st)
	{
		using namespace n_object_json;
		st = PayloadState();

		JsonValue v;
		if (!json_parse(text, v)) return false;
		if (v.type != JsonType::object_) return false;

		const JsonValue *c = json_member(v, "coord");
		if (c != nullptr && c->type == JsonType::object_)
		{
			const JsonValue *x = json_member(*c, "x");
			const JsonValue *y = json_member(*c, "y");
			const JsonValue *z = json_member(*c, "z");
			if (x != nullptr && x->type == JsonType::number_) st.x = x->num;
			if (y != nullptr && y->type == JsonType::number_) st.y = y->num;
			if (z != nullptr && z->type == JsonType::number_) st.z = z->num;
		}

		const JsonValue *t = json_member(v, "time");
		if (t != nullptr && t->type == JsonType::object_)
		{
			const JsonValue *s = json_member(*t, "start");
			const JsonValue *a = json_member(*t, "at");
			const JsonValue *e = json_member(*t, "end");
			if (s != nullptr && s->type == JsonType::number_) st.start = (long long)s->num;
			if (a != nullptr && a->type == JsonType::number_) st.at = (long long)a->num;
			if (e != nullptr && e->type == JsonType::number_) st.end = (long long)e->num;
		}

		const JsonValue *act = json_member(v, "action");
		if (act != nullptr && act->type == JsonType::number_)
		{
			st.has_action = true;
			if (act->is_uint) st.action = act->u;
			else st.action = (unsigned long long)act->num;
		}
		return true;
	}

	inline std::string object_payload(double x, double y, double z,
		long long start_time, long long at_time, long long end_time, unsigned long long action)
	{
		using namespace n_object_json;

		std::list<std::string> coord;
		coord.push_back(json_kv("x", json_double(x)));
		coord.push_back(json_kv("y", json_double(y)));
		coord.push_back(json_kv("z", json_double(z)));

		std::list<std::string> tm;
		tm.push_back(json_kv("start", json_number(start_time)));
		tm.push_back(json_kv("at", json_number(at_time)));
		tm.push_back(json_kv("end", json_number(end_time)));

		std::list<std::string> root;
		root.push_back(json_kv("coord", json_object(coord)));
		root.push_back(json_kv("time", json_object(tm)));
		root.push_back(json_kv("action", payload_number(action)));
		return json_object(root);
	}

}//namespace n_object_payload

#endif
