#include "tree_object.h"

#include "time/timeline.h"
#include "time/timepoint.h"

#include <algorithm>
#include <set>
#include <stdlib.h>

namespace n_tree {

	namespace {

		static std::string to_uuid_string(Object *o)
		{
			if (o == nullptr) return std::string();
			char *u = o->my_uuid();
			if (u != nullptr && *u != '\0') return std::string(u);
			return std::string();
		}

		static const char *relation_type_name(int t)
		{
			switch (t)
			{
			case 0: return "none";
			case 1: return "time";
			case 2: return "human";
			case 3: return "logic";
			case 4: return "mathematics";
			case 5: return "code";
			case 6: return "positional";
			default: return "unknown";
			}
		}

		static const char *timeline_status_name(int s)
		{
			switch (s)
			{
			case 0: return "zero";
			case 1: return "start";
			case 2: return "past";
			case 3: return "origin";
			case 4: return "now";
			case 5: return "future";
			default: return "unknown";
			}
		}

		struct ObjectTreeState
		{
			Ctree &out;
			const CtreeBuildOptions &opt;
			std::set<const Object *> visited;
			size_t object_count;
			size_t relation_count;
			size_t ref_count;
			bool limit_hit;
		};

		static void ot_apply_object(tree_node *n, Object *o)
		{
			if (n == nullptr || o == nullptr) return;
			std::string uuid = to_uuid_string(o);
			n->name = o->name;
			n->value = o->alias;
			n->object = o;
			n->object_uuid = uuid;
			n->set_time((long long)o->start_time, (long long)o->at_time, (long long)o->end_time);
			n->set_space(o->coord.x, o->coord.y, o->coord.z);
			n->set_attr("object_uuid", uuid);
			n->set_attr("object_id", std::to_string((long long)o->id));
			n->set_attr("object_name", o->name);
			if (!o->alias.empty()) n->set_attr("object_alias", o->alias);
			if (!o->package.empty()) n->set_attr("object_package", o->package);
			if (!o->description.empty()) n->set_attr("object_description", o->description);
			n->set_attr("action", std::to_string((unsigned long long)o->action));
			n->set_attr("priority", std::to_string((long long)o->priority));
			n->set_attr("count", std::to_string((long long)o->count));
			n->set_attr("family_count", std::to_string((unsigned long long)o->family.size()));
			n->set_attr("x", std::to_string(o->coord.x));
			n->set_attr("y", std::to_string(o->coord.y));
			n->set_attr("z", std::to_string(o->coord.z));
			n->set_attr("start_time", std::to_string((long long)o->start_time));
			n->set_attr("at_time", std::to_string((long long)o->at_time));
			n->set_attr("end_time", std::to_string((long long)o->end_time));
		}

		static tree_node *ot_add_object(ObjectTreeState &st, tree_node *parent, Object *o, int depth,
			const std::string &role)
		{
			tree_node *n;
			std::string uuid;

			if (o == nullptr) return nullptr;
			if (st.opt.max_nodes > 0 && st.out.node_count() >= st.opt.max_nodes)
			{
				st.limit_hit = true;
				return nullptr;
			}
			uuid = to_uuid_string(o);
			if (st.visited.count(o) != 0)
			{
				n = st.out.create_node(parent, "ObjectRef", o->name, uuid);
				if (n == nullptr) return nullptr;
				n->role = "object_ref";
				n->object = o;
				n->object_uuid = uuid;
				n->set_attr("cycle", "1");
				n->set_attr("object_uuid", uuid);
				st.ref_count++;
				return n;
			}
			st.visited.insert(o);
			st.object_count++;
			n = st.out.create_node(parent, "Object", o->name, o->alias);
			if (n == nullptr) return nullptr;
			n->role = role.empty() ? "object" : role;
			n->type_name = "Object";
			ot_apply_object(n, o);
			if (depth >= st.opt.max_depth)
			{
				if (!o->family.empty()) n->set_attr("truncated", "max_depth");
				return n;
			}
			{
				size_t idx = 0;
				for (std::list<void *>::const_iterator it = o->family.begin(); it != o->family.end(); ++it, ++idx)
				{
					Object *child = (Object *)(*it);
					tree_node *cn;
					if (child == nullptr) continue;
					if (st.opt.max_nodes > 0 && st.out.node_count() >= st.opt.max_nodes)
					{
						st.limit_hit = true;
						break;
					}
					cn = ot_add_object(st, n, child, depth + 1, "family");
					if (cn != nullptr)
					{
						cn->set_attr("family_index", std::to_string((unsigned long long)idx));
						/* family order is preserved in the child list */
					}
				}
			}
			if (st.opt.include_relations)
			{
				for (LIST_OBJ_RELATION::const_iterator it = o->l_relation.begin(); it != o->l_relation.end(); ++it)
				{
					ObjectRelation *orl = *it;
					tree_node *rn;
					if (orl == nullptr) continue;
					if (st.opt.max_nodes > 0 && st.out.node_count() >= st.opt.max_nodes)
					{
						st.limit_hit = true;
						break;
					}
					rn = st.out.create_node(n, "Relation", relation_type_name(orl->relation ? (int)orl->relation->type : 0),
						orl->relation ? relation_type_name((int)orl->relation->type) : "none");
					if (rn == nullptr) continue;
					rn->role = "relation";
					rn->type_name = "relation";
					if (orl->relation != nullptr)
					{
						rn->set_attr("relation_type", std::to_string((long long)(int)orl->relation->type));
						rn->set_attr("relation_name", relation_type_name((int)orl->relation->type));
						if (orl->relation->parameter != nullptr) rn->set_attr("parameter_present", "1");
					}
					{
						Object *target = (Object *)orl->obj;
						if (target != nullptr)
						{
							std::string tuuid = to_uuid_string(target);
							rn->object = target;
							rn->object_uuid = tuuid;
							rn->set_attr("target_uuid", tuuid);
							rn->set_attr("target_name", target->name);
							rn->set_attr("target_alias", target->alias);
							rn->set_time((long long)target->start_time, (long long)target->at_time,
								(long long)target->end_time);
							rn->set_space(target->coord.x, target->coord.y, target->coord.z);
						}
					}
					st.relation_count++;
				}
			}
			return n;
		}

	}

	Ctree_object_builder::Ctree_object_builder()
	{
		this->my_init();
	}

	Ctree_object_builder::~Ctree_object_builder()
	{
	}

	int Ctree_object_builder::my_init(void *p)
	{
		(void)p;
		this->name = "Ctree_object_builder";
		this->alias = "tree_object";
		return 0;
	}

	int Ctree_object_builder::build(Ctree &out, Object *root_object, const CtreeBuildOptions &opt)
	{
		ObjectTreeState st = { out, opt, std::set<const Object *>(), 0, 0, 0, false };
		tree_node *root;

		this->last_error.clear();
		if (root_object == nullptr)
		{
			this->last_error = "root object is null";
			return -1;
		}
		out.clear();
		out.kind = opt.kind.empty() ? "ObjectTree" : opt.kind;
		out.name = opt.root_name.empty() ? root_object->name : opt.root_name;
		out.alias = "object_tree";
		out.attrs["root_uuid"] = to_uuid_string(root_object);
		out.attrs["root_name"] = root_object->name;
		out.attrs["root_alias"] = root_object->alias;
		root = ot_add_object(st, nullptr, root_object, 0, "root");
		//ot_add_object used create_node(nullptr,...), which created a root node.
		if (root == nullptr) return -1;
		out.attrs["object_count"] = std::to_string((unsigned long long)st.object_count);
		out.attrs["relation_count"] = std::to_string((unsigned long long)st.relation_count);
		out.attrs["object_ref_count"] = std::to_string((unsigned long long)st.ref_count);
		if (st.limit_hit)
		{
			out.attrs["truncated"] = "max_nodes";
			CtreeDiagnostic d;
			d.severity = "warning";
			d.code = "node-limit";
			d.message = "object tree node limit reached";
			out.diagnostics.push_back(d);
		}
		root->set_attr("object_count", out.attrs["object_count"]);
		root->set_attr("relation_count", out.attrs["relation_count"]);
		return 0;
	}

	Ctree_time_builder::Ctree_time_builder()
	{
		this->my_init();
	}

	Ctree_time_builder::~Ctree_time_builder()
	{
	}

	int Ctree_time_builder::my_init(void *p)
	{
		(void)p;
		this->name = "Ctree_time_builder";
		this->alias = "tree_time";
		return 0;
	}

	int Ctree_time_builder::build_timeline(Ctree &out, Object *timeline_obj, const CtreeBuildOptions &opt)
	{
		Ctimeline *timeline = (Ctimeline *)timeline_obj;
		std::vector<TimePoint *> points;
		tree_node *root;
		long long tmin = 0;
		long long tmax = 0;
		size_t object_refs = 0;

		this->last_error.clear();
		if (timeline == nullptr)
		{
			this->last_error = "timeline is null";
			return -1;
		}
		for (std::list<TimePoint *>::const_iterator it = timeline->time_point_list.begin();
			it != timeline->time_point_list.end(); ++it)
		{
			if (*it != nullptr) points.push_back(*it);
		}
		std::stable_sort(points.begin(), points.end(), [](TimePoint *a, TimePoint *b) { return a->timer < b->timer; });

		out.clear();
		out.kind = opt.kind.empty() ? "TimeTree" : opt.kind;
		out.name = opt.root_name.empty() ? "timeline" : opt.root_name;
		out.alias = "time_tree";
		out.attrs["origin_timer"] = std::to_string((long long)timeline->origin.timer);
		out.attrs["time_point_count"] = std::to_string((unsigned long long)points.size());
		root = out.create_root("TimeTree", out.name, out.name);
		if (root == nullptr) return -1;
		root->role = "root";
		root->set_time((long long)timeline->origin.timer, (long long)timeline->origin.timer,
			(long long)timeline->origin.timer);
		root->set_attr("origin_timer", std::to_string((long long)timeline->origin.timer));
		root->set_attr("origin_status", timeline_status_name((int)timeline->origin.status));
		root->set_attr("origin_scale", std::to_string((long long)(int)timeline->origin.time_scale));
		for (size_t i = 0; i < points.size(); ++i)
		{
			TimePoint *tp = points[i];
			tree_node *tn;
			std::string name = "@" + std::to_string((long long)tp->timer);
			if (i == 0) { tmin = (long long)tp->timer; tmax = (long long)tp->timer; }
			if ((long long)tp->timer < tmin) tmin = (long long)tp->timer;
			if ((long long)tp->timer > tmax) tmax = (long long)tp->timer;
			tn = out.create_node(root, "TimePoint", name, std::to_string((long long)tp->timer));
			if (tn == nullptr) return -1;
			tn->role = "time_point";
			tn->type_name = "timepoint";
			tn->set_time((long long)tp->timer, (long long)tp->timer, (long long)tp->timer);
			tn->set_attr("timer", std::to_string((long long)tp->timer));
			tn->set_attr("status", timeline_status_name((int)tp->status));
			tn->set_attr("time_scale", std::to_string((long long)(int)tp->time_scale));
			tn->set_attr("clock_start", std::to_string((long long)tp->clock_start));
			tn->set_attr("clock_end", std::to_string((long long)tp->clock_end));
			tn->set_attr("clock_now", std::to_string((long long)tp->clock_now));
			tn->set_attr("object_count", std::to_string((unsigned long long)tp->object_list.size()));
			for (std::list<void *>::const_iterator oit = tp->object_list.begin(); oit != tp->object_list.end(); ++oit)
			{
				Object *o = (Object *)(*oit);
				tree_node *on;
				std::string uuid = to_uuid_string(o);
				on = out.create_node(tn, "ObjectRef", o ? o->name : "object", uuid);
				if (on == nullptr) return -1;
				on->role = "object";
				on->type_name = "object_ref";
				if (o != nullptr)
				{
					on->object = o;
					on->object_uuid = uuid;
					on->set_time((long long)o->start_time, (long long)o->at_time, (long long)o->end_time);
					on->set_space(o->coord.x, o->coord.y, o->coord.z);
					on->set_attr("object_uuid", uuid);
					on->set_attr("object_name", o->name);
					on->set_attr("action", std::to_string((unsigned long long)o->action));
					on->set_attr("x", std::to_string(o->coord.x));
					on->set_attr("y", std::to_string(o->coord.y));
					on->set_attr("z", std::to_string(o->coord.z));
				}
				object_refs++;
			}
		}
		root->set_time(tmin, tmin, tmax);
		out.attrs["object_refs"] = std::to_string((unsigned long long)object_refs);
		out.attrs["start_time"] = std::to_string(tmin);
		out.attrs["end_time"] = std::to_string(tmax);
		root->set_attr("object_refs", out.attrs["object_refs"]);
		root->set_attr("start_time", out.attrs["start_time"]);
		root->set_attr("end_time", out.attrs["end_time"]);
		return 0;
	}

	int Ctree_time_builder::build_world(Ctree &out, const std::vector<Ctree *> &snapshots,
		const std::vector<long long> &times, const CtreeBuildOptions &opt)
	{
		tree_node *root;
		size_t copied = 0;

		this->last_error.clear();
		out.clear();
		out.kind = opt.kind.empty() ? "WorldTree" : opt.kind;
		out.name = opt.root_name.empty() ? "world" : opt.root_name;
		out.alias = "world_tree";
		out.attrs["snapshot_count"] = std::to_string((unsigned long long)snapshots.size());
		root = out.create_root("WorldTree", out.name, out.name);
		if (root == nullptr) return -1;
		root->role = "root";
		for (size_t i = 0; i < snapshots.size(); ++i)
		{
			Ctree *snap = snapshots[i];
			long long t = (i < times.size()) ? times[i] : (long long)i;
			tree_node *sn;
			std::string label = "t=" + std::to_string(t);
			if (snap == nullptr) continue;
			sn = out.create_node(root, "Snapshot", label, snap->name);
			if (sn == nullptr) return -1;
			sn->role = "snapshot";
			sn->type_name = "snapshot";
			sn->set_time(t, t, t);
			sn->set_attr("index", std::to_string((unsigned long long)i));
			sn->set_attr("time", std::to_string(t));
			sn->set_attr("snapshot_kind", snap->kind);
			sn->set_attr("snapshot_name", snap->name);
			if (!snap->language.empty()) sn->set_attr("language", snap->language);
			for (tree_list::const_iterator it = snap->list.begin(); it != snap->list.end(); ++it)
			{
				tree_node *copy;
				if (*it == nullptr) continue;
				copy = out.clone_node(*it);
				if (copy == nullptr) continue;
				sn->add_sub_node(copy);
				copied++;
			}
		}
		out.attrs["copied_roots"] = std::to_string((unsigned long long)copied);
		if (!snapshots.empty())
		{
			long long first = times.empty() ? 0 : times[0];
			long long last = times.empty() ? (long long)snapshots.size() - 1 : times[times.size() - 1];
			root->set_time(first, first, last);
			out.attrs["start_time"] = std::to_string(first);
			out.attrs["end_time"] = std::to_string(last);
		}
		return 0;
	}

}

using namespace n_tree;

#ifndef TREE_OBJECT_TEST
#define TREE_OBJECT_TEST 0//1
#endif

#if TREE_OBJECT_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	return 0;
}
#endif
