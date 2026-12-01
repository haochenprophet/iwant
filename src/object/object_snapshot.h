#ifndef OBJECT_SNAPSHOT_H
#define OBJECT_SNAPSHOT_H

#include "relation/relation_row.h"
#include <string>
#include <list>
#include <set>

/*
 Round 045: world snapshot text (objects + relations + family edges).
 One record per line:
   O|<uuid>|<name>|<class_name>|<action>|<payload...>   (payload is the rest of the line)
   R|<source_uuid>|<type>|<target_uuid>
   P|<parent_uuid>|<child_uuid>|<nextsibling_uuid>
 Fields before the last must not contain '|' or newline. The last field may contain '|' but not newline.
*/

namespace n_object_snapshot {

	struct ObjRecord
	{
		std::string uuid;
		std::string name;
		std::string class_name;
		unsigned long long action;
		std::string payload;
		ObjRecord() : action(0) {}
	};

	struct FamRow
	{
		std::string parent;
		std::string uuid;
		std::string nextsibling;
		FamRow() {}
		FamRow(const char *p, const char *u, const char *n)
			: parent(p ? p : ""), uuid(u ? u : ""), nextsibling(n ? n : "") {}
	};

	inline bool clean_field(const std::string &s)
	{
		return s.find('|') == std::string::npos && s.find('\n') == std::string::npos && s.find('\r') == std::string::npos;
	}

	inline bool clean_last(const std::string &s)
	{
		return s.find('\n') == std::string::npos && s.find('\r') == std::string::npos;
	}

	inline std::string snapshot_to_text(const std::list<ObjRecord> &objs,
		const std::list<n_relation::RelationRow> &rels, const std::list<FamRow> &fams)
	{
		std::string out;
		char buf[32];
		std::list<ObjRecord>::const_iterator o;
		for (o = objs.begin(); o != objs.end(); ++o)
		{
			if (!clean_field(o->uuid) || !clean_field(o->name) || !clean_field(o->class_name) || !clean_last(o->payload)) continue;
			snprintf(buf, sizeof(buf), "%llu", o->action);
			out += "O|" + o->uuid + "|" + o->name + "|" + o->class_name + "|" + std::string(buf) + "|" + o->payload + "\n";
		}
		std::list<n_relation::RelationRow>::const_iterator r;
		for (r = rels.begin(); r != rels.end(); ++r)
		{
			if (!clean_field(r->uuid) || !clean_field(r->type) || !clean_last(r->value_uuid)) continue;
			out += "R|" + r->uuid + "|" + r->type + "|" + r->value_uuid + "\n";
		}
		std::list<FamRow>::const_iterator f;
		for (f = fams.begin(); f != fams.end(); ++f)
		{
			if (!clean_field(f->parent) || !clean_field(f->uuid) || !clean_last(f->nextsibling)) continue;
			out += "P|" + f->parent + "|" + f->uuid + "|" + f->nextsibling + "\n";
		}
		return out;
	}

	//split into exactly n fields; the last field keeps any remaining '|'
	//Round 046: duplicate uuid policy = first wins, duplicates counted.
	inline int duplicate_uuid_count(const std::list<ObjRecord> &objs)
	{
		std::set<std::string> seen;
		int dups = 0;
		std::list<ObjRecord>::const_iterator it;
		for (it = objs.begin(); it != objs.end(); ++it)
		{
			if (seen.count(it->uuid) != 0) { dups++; continue; }
			seen.insert(it->uuid);
		}
		return dups;
	}

	//Round 047: duplicate edge policy.
	//relations: duplicates are counted but kept (multi-edge allowed)
	//family: (parent,child) must be unique; later duplicates are dropped, first wins
	inline int duplicate_relation_count(const std::list<n_relation::RelationRow> &rels)
	{
		int dups = 0;
		for (std::list<n_relation::RelationRow>::const_iterator i = rels.begin(); i != rels.end(); ++i)
		{
			bool seen = false;
			for (std::list<n_relation::RelationRow>::const_iterator j = rels.begin(); j != i; ++j)
			{
				if (j->uuid == i->uuid && j->type == i->type && j->value_uuid == i->value_uuid) { seen = true; break; }
			}
			if (seen) dups++;
		}
		return dups;
	}

	inline int duplicate_family_edge_count(const std::list<FamRow> &fams)
	{
		int dups = 0;
		for (std::list<FamRow>::const_iterator i = fams.begin(); i != fams.end(); ++i)
		{
			bool seen = false;
			for (std::list<FamRow>::const_iterator j = fams.begin(); j != i; ++j)
			{
				if (j->parent == i->parent && j->uuid == i->uuid) { seen = true; break; }
			}
			if (seen) dups++;
		}
		return dups;
	}

	inline int dedupe_family_rows(std::list<FamRow> &fams)
	{
		int removed = 0;
		std::list<FamRow> out;
		for (std::list<FamRow>::iterator i = fams.begin(); i != fams.end(); ++i)
		{
			bool seen = false;
			for (std::list<FamRow>::iterator j = out.begin(); j != out.end(); ++j)
			{
				if (j->parent == i->parent && j->uuid == i->uuid) { seen = true; break; }
			}
			if (seen) { removed++; continue; }
			out.push_back(*i);
		}
		fams.swap(out);
		return removed;
	}

	inline bool split_fields(const std::string &line, std::string *out, int n)
	{
		size_t start = 0;
		for (int i = 0; i < n - 1; ++i)
		{
			size_t p = line.find('|', start);
			if (p == std::string::npos) return false;
			out[i] = line.substr(start, p - start);
			start = p + 1;
		}
		out[n - 1] = line.substr(start);
		return true;
	}

	inline bool snapshot_from_text(const std::string &text, std::list<ObjRecord> &objs,
		std::list<n_relation::RelationRow> &rels, std::list<FamRow> &fams)
	{
		size_t pos = 0;
		while (pos <= text.size())
		{
			size_t e = text.find('\n', pos);
			std::string line = (e == std::string::npos) ? text.substr(pos) : text.substr(pos, e - pos);
			pos = (e == std::string::npos) ? text.size() + 1 : e + 1;
			if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
			if (line.empty()) continue;
			if (line.size() < 2 || line[1] != '|') return false;

			if (line[0] == 'O')
			{
				std::string p[6];
				if (!split_fields(line, p, 6)) return false;
				ObjRecord rec;
				rec.uuid = p[1]; rec.name = p[2]; rec.class_name = p[3];
				rec.action = (unsigned long long)strtoull(p[4].c_str(), nullptr, 10);
				rec.payload = p[5];
				objs.push_back(rec);
			}
			else if (line[0] == 'R')
			{
				std::string p[4];
				if (!split_fields(line, p, 4)) return false;
				rels.push_back(n_relation::RelationRow(p[1].c_str(), p[2].c_str(), p[3].c_str()));
			}
			else if (line[0] == 'P')
			{
				std::string p[4];
				if (!split_fields(line, p, 4)) return false;
				fams.push_back(FamRow(p[1].c_str(), p[2].c_str(), p[3].c_str()));
			}
			else return false;
		}
		return true;
	}

}//namespace n_object_snapshot

#endif
