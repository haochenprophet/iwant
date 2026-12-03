#include "relation.h"
#include "relation_class.h"
#include "relation_action.i"
#include "relation_sql.h"
#include <stdio.h>

REGISTER_OBJECT_CLASS(Crelation)//Round 004: make Crelation constructible by name

namespace n_relation {

	Crelation::Crelation()
	{
		this->my_init();
	}

	Crelation::~Crelation()
	{
		this->clear();//free owned Orelation before Object releases ObjectRelation
	}

	int Crelation::my_init(void *p)
	{
		this->name = "Crelation";
		this->alias = "relation";
		this->s_target = "";
		this->s_type = "";
		return 0;
	}

	const char *Crelation::type_name(RelationType t)
	{
		if (t == RelationType::time) return "time";
		if (t == RelationType::human) return "human";
		if (t == RelationType::logic) return "logic";
		if (t == RelationType::mathematics) return "mathematics";
		if (t == RelationType::code) return "code";
		if (t == RelationType::positional) return "positional";
		return "none";
	}

	int Crelation::type_from_name(const char *name, RelationType *out)
	{
		if (name == nullptr || out == nullptr) return -1;
		if (strcmp(name, "time") == 0) { *out = RelationType::time; return 0; }
		if (strcmp(name, "human") == 0) { *out = RelationType::human; return 0; }
		if (strcmp(name, "logic") == 0) { *out = RelationType::logic; return 0; }
		if (strcmp(name, "mathematics") == 0) { *out = RelationType::mathematics; return 0; }
		if (strcmp(name, "code") == 0) { *out = RelationType::code; return 0; }
		if (strcmp(name, "positional") == 0) { *out = RelationType::positional; return 0; }
		return -1;
	}

	//Round 014: attach persisted rows back to the source object.
	//rows come from the database; by_uuid resolves target objects (uuid -> instance).
	int Crelation::attach_rows(Object *source, const std::list<RelationRow> &rows,
		std::map<std::string, Object *> &by_uuid, int *missing)
	{
		if (source == nullptr) return -1;
		if (missing != nullptr) *missing = 0;

		std::list<RelationRow> mine;
		n_relation::filter_relation_rows(rows, source->uuid.c_str(), mine);

		int n = 0;
		std::list<RelationRow>::iterator it;
		for (it = mine.begin(); it != mine.end(); ++it)
		{
			std::map<std::string, Object *>::iterator t = by_uuid.find(it->value_uuid);
			if (t == by_uuid.end() || t->second == nullptr)
			{
				if (missing != nullptr) (*missing)++;
				continue;
			}
			RelationType type = n_relation::relation_type_from_name(it->type.c_str());
			if (type == RelationType::none)
			{
				if (missing != nullptr) (*missing)++;
				continue;
			}
			Orelation *r = this->new_relation(type);
			if (0 != source->add_relation(t->second, r)) continue;
			n++;
		}
		return n;
	}

	Object *Crelation::find_target()
	{
		if (this->s_target.empty()) return nullptr;
		LIST_FAMILY::iterator it;
		for (it = this->family.begin(); it != this->family.end(); ++it)
		{
			Object *o = (Object *)(*it);
			if (o == nullptr) continue;
			if (o->isMe((char *)this->s_target.c_str())) return o;
		}
		return nullptr;
	}

	Orelation *Crelation::new_relation(RelationType t)
	{
		Orelation *r = new Orelation();
		r->set(nullptr, t);
		this->owned.push_back(r);
		return r;
	}

	// ---------------------------------------------------------------- actions

	int Crelation::add(void *p)
	{
		RelationType t = RelationType::none;
		if (0 != this->type_from_name(this->s_type.c_str(), &t)) return -1;
		Object *target = this->find_target();
		if (target == nullptr)
		{
			printf("relation: target '%s' not found in family\n", this->s_target.c_str());
			return -1;
		}
		if (target == this) return -1;//no self relation

		Orelation *r = this->new_relation(t);
		if (0 != this->add_relation(target, r)) return -1;
		if (this->silent == 0) printf("relation: %s -> %s (%s)\n", this->name.c_str(), this->s_target.c_str(), this->type_name(t));
		return 0;
	}

	int Crelation::list(void *p)
	{
		int n = 0;
		LIST_OBJ_RELATION::iterator it;
		for (it = this->l_relation.begin(); it != this->l_relation.end(); ++it)
		{
			ObjectRelation *er = (ObjectRelation *)(*it);
			if (er == nullptr) continue;
			Object *o = (Object *)er->obj;
			const char *tn = (er->relation != nullptr) ? this->type_name(er->relation->type) : "none";
			printf("[%d] %s -> %s (%s)\n", ++n, this->name.c_str(), (o != nullptr) ? o->name.c_str() : "(null)", tn);
		}
		if (n == 0) printf("relation: no relation\n");
		return (n == 0) ? -1 : 0;
	}

	int Crelation::find(void *p)
	{
		RelationType t = RelationType::none;
		if (0 != this->type_from_name(this->s_type.c_str(), &t)) return -1;

		int n = 0;
		LIST_OBJ_RELATION::iterator it;
		for (it = this->l_relation.begin(); it != this->l_relation.end(); ++it)
		{
			ObjectRelation *er = (ObjectRelation *)(*it);
			if (er == nullptr || er->relation == nullptr) continue;
			if (er->relation->type != t) continue;
			Object *o = (Object *)er->obj;
			printf("[%d] %s -> %s (%s)\n", ++n, this->name.c_str(), (o != nullptr) ? o->name.c_str() : "(null)", this->type_name(t));
		}
		if (n == 0) printf("relation: no %s relation\n", this->type_name(t));
		return (n == 0) ? -1 : 0;
	}

	int Crelation::clear(void *p)
	{
		std::list<Orelation *>::iterator it;
		for (it = this->owned.begin(); it != this->owned.end(); ++it) delete (*it);
		this->owned.clear();
		return this->clear_relation();
	}

	int Crelation::who_cmd(void *p)
	{
		RelationType t = RelationType::none;
		if (!this->s_type.empty() && 0 != this->type_from_name(this->s_type.c_str(), &t))
		{
			printf("relation: unknown type '%s'\n", this->s_type.c_str());
			return -1;
		}
		Object *target = this->find_target();
		if (target == nullptr)
		{
			printf("relation: target '%s' not found in family\n", this->s_target.c_str());
			return -1;
		}

		std::list<Object *> out;
		int n = this->relation_source(target, t, out);
		int i = 0;
		std::list<Object *>::iterator it;
		for (it = out.begin(); it != out.end(); ++it)
		{
			Object *o = (Object *)(*it);
			printf("[%d] %s -> %s (%s)\n", ++i, o->name.c_str(), target->name.c_str(), this->type_name(t));
		}
		if (n == 0) printf("relation: no source -> %s\n", target->name.c_str());
		return (n == 0) ? -1 : 0;
	}

	int Crelation::to_sql(void *p)
	{
		int n = 0;
		LIST_OBJ_RELATION::iterator it;
		for (it = this->l_relation.begin(); it != this->l_relation.end(); ++it)
		{
			ObjectRelation *er = (ObjectRelation *)(*it);
			if (er == nullptr || er->relation == nullptr || er->obj == nullptr) continue;
			Object *o = (Object *)er->obj;
			std::string sql = n_relation::relation_insert_sql(this->uuid.c_str(), this->name.c_str(),
				o->uuid.c_str(), o->name.c_str(), this->type_name(er->relation->type));
			printf("%s\n", sql.c_str());
			n++;
		}
		if (n == 0) printf("relation: no relation to persist\n");
		return (n == 0) ? -1 : 0;
	}

	int Crelation::help(void *p)
	{
		this->action_help(relation_action, (int)RELATION_ACTION_COUNT);
		printf("%s\n", RELATION_TYPES);
		return 0;
	}

	// ------------------------------------------------- command object protocol

	int Crelation::set_action_parameter(int argc, char *argv[])
	{
		this->s_target = "";
		this->s_type = "";

		if (this->action == (ACTION_T)RelationAtcion::add)
		{
			if (argc < 4) return -1;
			this->s_target = argv[2];
			this->s_type = argv[3];
		}
		else if (this->action == (ACTION_T)RelationAtcion::find)
		{
			if (argc < 3) return -1;
			this->s_type = argv[2];
		}
		else if (this->action == (ACTION_T)RelationAtcion::who)
		{
			if (argc < 3) return -1;
			this->s_target = argv[2];
			if (argc > 3) this->s_type = argv[3];
		}
		return 0;
	}

	int Crelation::do_action(void *a)
	{
		if (this->action == (ACTION_T)RelationAtcion::add) { this->set_main_ret(this->add()); return 0; }
		if (this->action == (ACTION_T)RelationAtcion::list) { this->set_main_ret(this->list()); return 0; }
		if (this->action == (ACTION_T)RelationAtcion::find) { this->set_main_ret(this->find()); return 0; }
		if (this->action == (ACTION_T)RelationAtcion::clear) { this->set_main_ret(this->clear()); return 0; }
		if (this->action == (ACTION_T)RelationAtcion::who) { this->set_main_ret(this->who_cmd()); return 0; }
		if (this->action == (ACTION_T)RelationAtcion::sql) { this->set_main_ret(this->to_sql()); return 0; }
		if (this->action == (ACTION_T)RelationAtcion::help) { this->set_main_ret(this->help()); return 0; }
		return 0;
	}

	int Crelation::deal_cmd(int argc, char *argv[])
	{
		if (argc < 2) { this->help(); return -1; }
		this->cmd.argc = argc;
		this->cmd.argv = argv;
		if (this->get_cmd(argc, argv, (char *)"silent") > 0) this->silent = 1;

		this->action = this->get_action(relation_action, (int)RELATION_ACTION_COUNT, argv[1]);
		if (this->action == 0) { this->help(); return -1; }
		if (0 != this->set_action_parameter(argc, argv)) { this->help(); return -1; }

		this->do_action();
		return (this->main_return_value == 0) ? 0 : -1;
	}

}//namespace n_relation

#if RELATION_TEST
int main(int argc, char *argv[])
{
	Crelation r;
	r.deal_cmd(argc, argv);
	return r.main_return_value;
}
#endif
