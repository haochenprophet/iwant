#include "tree_db.h"

#include "object/object_json.h"

#include <ctime>
#include <fstream>
#include <sstream>

namespace n_tree_db {

	namespace {

		static std::string tdb_escape(const std::string &in)
		{
			std::ostringstream out;
			for (size_t i = 0; i < in.size(); ++i)
			{
				unsigned char c = (unsigned char)in[i];
				switch (c)
				{
				case '"': out << "\\\""; break;
				case '\\': out << "\\\\"; break;
				case '\n': out << "\\n"; break;
				case '\r': out << "\\r"; break;
				case '\t': out << "\\t"; break;
				case '\b': out << "\\b"; break;
				case '\f': out << "\\f"; break;
				default:
					if (c < 0x20)
					{
						char buf[8];
						snprintf(buf, sizeof(buf), "\\u%04X", (unsigned int)c);
						out << buf;
					}
					else out << (char)c;
				}
			}
			return out.str();
		}

		static std::string tdb_jstr(const n_object_json::JsonValue &v, const char *key, const std::string &fb = "")
		{
			const n_object_json::JsonValue *m = n_object_json::json_member(v, key);
			if (m != nullptr && m->type == n_object_json::JsonType::string_) return m->str;
			return fb;
		}

		static long long tdb_jint(const n_object_json::JsonValue &v, const char *key, long long fb = 0)
		{
			const n_object_json::JsonValue *m = n_object_json::json_member(v, key);
			if (m == nullptr || m->type != n_object_json::JsonType::number_) return fb;
			if (m->is_uint) return (long long)m->u;
			return (long long)m->num;
		}

	}

	Ctree_db::Ctree_db()
	{
		this->my_init();
	}

	Ctree_db::~Ctree_db()
	{
	}

	int Ctree_db::my_init(void *p)
	{
		(void)p;
		this->name = "Ctree_db";
		this->alias = "tree_db";
		return 0;
	}

	int Ctree_db::put(const std::string &id, const Ctree &tree, const std::string &kind)
	{
		Entry e;
		std::map<std::string, Entry>::iterator it;

		if (id.empty()) return -1;
		it = this->entries.find(id);
		if (it != this->entries.end()) e.version = it->second.version + 1;
		else e.version = 1;
		e.id = id;
		e.kind = kind.empty() ? tree.kind : kind;
		e.name = tree.name;
		e.updated_at = (long long)time(nullptr);
		e.json = tree.to_json(false, true, true);
		this->entries[id] = e;
		return 0;
	}

	int Ctree_db::get(const std::string &id, Ctree &out) const
	{
		std::map<std::string, Entry>::const_iterator it = this->entries.find(id);
		std::string err;
		if (it == this->entries.end()) return -1;
		if (out.from_json(it->second.json, &err) != 0) return -1;
		return 0;
	}

	bool Ctree_db::has(const std::string &id) const
	{
		return this->entries.count(id) != 0;
	}

	int Ctree_db::remove(const std::string &id)
	{
		std::map<std::string, Entry>::iterator it = this->entries.find(id);
		if (it == this->entries.end()) return -1;
		this->entries.erase(it);
		return 0;
	}

	std::vector<std::string> Ctree_db::ids() const
	{
		std::vector<std::string> out;
		for (std::map<std::string, Entry>::const_iterator it = this->entries.begin(); it != this->entries.end(); ++it)
			out.push_back(it->first);
		return out;
	}

	int Ctree_db::save(const std::string &path) const
	{
		std::ofstream out;
		std::ostringstream json;
		bool first = true;

		if (path.empty()) return -1;
		json << "{\"schema\":\"tree_db/1\",\"entries\":[";
		for (std::map<std::string, Entry>::const_iterator it = this->entries.begin(); it != this->entries.end(); ++it)
		{
			const Entry &e = it->second;
			if (!first) json << ",";
			first = false;
			json << "{\"id\":\"" << tdb_escape(e.id) << "\"";
			json << ",\"kind\":\"" << tdb_escape(e.kind) << "\"";
			json << ",\"name\":\"" << tdb_escape(e.name) << "\"";
			json << ",\"version\":" << e.version;
			json << ",\"updated_at\":" << e.updated_at;
			json << ",\"tree_json\":\"" << tdb_escape(e.json) << "\"}";
		}
		json << "]}";
		out.open(path.c_str(), std::ios::binary | std::ios::trunc);
		if (!out.is_open()) return -1;
		out << json.str();
		out.close();
		return out ? 0 : -1;
	}

	int Ctree_db::load(const std::string &path, std::string *error)
	{
		std::ifstream in(path.c_str(), std::ios::binary);
		std::string text;
		char buf[4096];
		n_object_json::JsonValue root;
		const n_object_json::JsonValue *entries;
		size_t i;

		if (error) error->clear();
		if (!in.is_open())
		{
			if (error) *error = "cannot open tree db: " + path;
			return -1;
		}
		while (in.read(buf, sizeof(buf)) || in.gcount() > 0) text.append(buf, (size_t)in.gcount());
		in.close();
		if (!n_object_json::json_parse(text, root) || root.type != n_object_json::JsonType::object_)
		{
			if (error) *error = "invalid tree db JSON";
			return -1;
		}
		if (tdb_jstr(root, "schema") != "tree_db/1")
		{
			if (error) *error = "unsupported tree db schema";
			return -1;
		}
		entries = n_object_json::json_member(root, "entries");
		if (entries == nullptr || entries->type != n_object_json::JsonType::array_)
		{
			if (error) *error = "tree db has no entries array";
			return -1;
		}
		this->entries.clear();
		for (i = 0; i < entries->arr.size(); ++i)
		{
			const n_object_json::JsonValue &ev = entries->arr[i];
			Entry e;
			if (ev.type != n_object_json::JsonType::object_) continue;
			e.id = tdb_jstr(ev, "id");
			e.kind = tdb_jstr(ev, "kind");
			e.name = tdb_jstr(ev, "name");
			e.version = tdb_jint(ev, "version", 0);
			e.updated_at = tdb_jint(ev, "updated_at", 0);
			e.json = tdb_jstr(ev, "tree_json");
			if (!e.id.empty()) this->entries[e.id] = e;
		}
		return 0;
	}

}

using namespace n_tree_db;

#ifndef TREE_DB_TEST
#define TREE_DB_TEST 0//1
#endif

#if TREE_DB_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
