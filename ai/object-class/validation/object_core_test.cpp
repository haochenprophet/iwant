// R1 object-class core tests: identity (name/where/uuid/id), dynamic add
// (family/relation/ex_func), space-time locator, guarded dispatch, actions.
#include "object/object.h"
#include "relation/relation.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

static int g_pass = 0;
static int g_fail = 0;

static void check(const char *name, bool ok, const std::string &detail = std::string())
{
	if (ok) ++g_pass;
	else
	{
		++g_fail;
		std::printf("FAIL  %s", name);
		if (!detail.empty()) std::printf("  [%s]", detail.c_str());
		std::printf("\n");
	}
}

// object.cpp calls runcmd() from ex_func; the core gate stubs it out.
int runcmd(void *cmd)
{
	(void)cmd;
	return 0;
}

static std::vector<std::string> g_order;

static int fn_ret0(void *p) { (void)p; g_order.push_back("ret0"); return 0; }
static int fn_ret7(void *p) { (void)p; g_order.push_back("ret7"); return 7; }
static int fn_ret3(void *p) { (void)p; g_order.push_back("ret3"); return 3; }

class CtestNode : public Object
{
public:
	int cmd_count;
	int last_argc;
	std::string last_cmd;

	CtestNode(const char *name = "test", const char *alias = "test")
	{
		this->name = name;
		this->alias = alias;
		this->cmd_count = 0;
		this->last_argc = 0;
	}
	int deal_cmd(int argc, char *argv[]) override
	{
		++this->cmd_count;
		this->last_argc = argc;
		this->last_cmd = (argc > 0 && argv != nullptr) ? argv[0] : "";
		return 0;
	}
};

class CproxyNode : public CtestNode
{
public:
	Object *target;

	CproxyNode() : CtestNode("proxy", "proxy"), target(nullptr) {}
	Object *where() override { return this->target ? this->target : this; }
};

class CrunNode : public CtestNode
{
public:
	CrunNode(const char *name, const char *alias) : CtestNode(name, alias) {}
	int runme(void *myname, void *p) override
	{
		(void)p;
		if (myname != nullptr && strcmp((char *)myname, "ping") == 0) return 42;
		return -1;
	}
};

static bool has_ptr(const std::list<void *> &l, void *p)
{
	for (std::list<void *>::const_iterator it = l.begin(); it != l.end(); ++it)
		if (*it == p) return true;
	return false;
}

static bool cmp_name(Object &a, Object &b) { return a.name < b.name; }

static std::string ptr_key(Object *o)
{
	std::ostringstream os;

	os << "0x" << std::hex << (unsigned long long)(uintptr_t)o;
	return os.str();
}

static void test_identity()
{
	Object a;
	Object b;

	check("identity id", a.id > 0 && b.id > a.id, std::to_string(a.id) + "/" + std::to_string(b.id));
	check("identity name prefix", a.name.compare(0, 6, "Object") == 0, a.name);
	check("identity alias role", a.alias == "Object" && b.alias == "Object" && a.symbol == "Object", a.alias);
	check("identity uuid", a.uuid.size() == 32 && b.uuid.size() == 32 && a.uuid != b.uuid, a.uuid);
	check("identity my_uuid", strcmp(a.my_uuid(), a.uuid.c_str()) == 0);
	check("identity my_id", a.my_id() == a.id);
	check("identity where/get_class", a.where() == &a && a.get_class() == &a);
	check("identity when", a.when() == &a.start_time);
	check("identity isMe name", a.isMe(a.name) > 0 && a.isMe(b.name) == 0);
	check("identity isMe alias", a.isMe(std::string(a.alias)) > 0);
	check("identity isMe id", a.isMe((int)a.id) > 0 && a.isMe((int)b.id) == 0);
	check("identity operator== object", a == &a && !(a == &b));
	check("identity operator== char", a == (char *)a.name.c_str() && !(a == (char *)b.name.c_str()));
	check("identity operator== string", a == a.name && !(a == b.name));
	check("identity operator== id", a == (int)a.id);
	check("identity operator!=", a != &b && a != (int)b.id);
	check("identity who returns this", a.who() == &a);
	check("identity myName returns self", (a.myName(&a), true));

	std::string wt = a.where_text();
	check("identity where_text name", wt.find("name=" + a.name) != std::string::npos, wt);
	check("identity where_text uuid", wt.find("uuid=" + a.uuid) != std::string::npos, wt);
	check("identity where_text where", wt.find("where=0x") != std::string::npos, wt);
	check("identity where_text coord/time", wt.find("coord=(") != std::string::npos &&
		wt.find("time=[") != std::string::npos, wt);
	check("identity Otime owned tm", a.tm_start == &a.tm_start_buf && a.tm_at == &a.tm_at_buf &&
		a.tm_end == &a.tm_end_buf && a.tm_start != a.tm_at && a.tm_at != a.tm_end, "");
	check("identity null guards", !a.is_path(nullptr) && !a.is_identifier(nullptr) && !a.is_definable(nullptr));
	check("identity path helpers", a.is_identifier((char *)"abc_1") && !a.is_identifier((char *)"1abc") &&
		a.is_path((char *)"a/b") && a.is_definable((char *)"a/b"));

	CproxyNode px;
	Object target;
	px.target = &target;
	check("identity proxy where", px.where() == &target && target.where() == &target);
	std::string pt = px.where_text();
	check("identity proxy where_text", pt.find("where=0x") != std::string::npos &&
		pt.find("self=0x") != std::string::npos, pt);
}

static void test_family_add_remove()
{
	CtestNode root("root", "root"), a("alpha", "role-a"), b("beta", "role-b"), c("gamma", "role-c");

	Object *ret = root.add(&a);
	check("add object returns this", ret == &root && root.family.size() == 1 && has_ptr(a.exist_family, &root));
	root.add(&a);
	check("add object idempotent", root.family.size() == 1 && a.exist_family.size() == 1);
	root + &b + &c;
	check("operator+ chains", root.family.size() == 3 && has_ptr(b.exist_family, &root) && has_ptr(c.exist_family, &root));

	Object &minus_ref = root - &b;
	check("operator- symmetric", &minus_ref == &root && root.family.size() == 2 && !has_ptr(b.exist_family, &root));

	check("remove present", root.remove(&a) == 1 && root.family.size() == 1 && !has_ptr(a.exist_family, &root));
	check("remove absent", root.remove(&a) == 0 && root.remove(nullptr) == 0);

	root.addMe(&a);
	root.removeMe(&a);
	check("removeMe reverse cleanup", !has_ptr(root.family, &a) && a.exist_family.empty() &&
		root.family.size() == 1);

	Orelation rel;
	rel.set(nullptr, RelationType::code);
	check("add relation", root.add(&a, &rel) == 0 && root.relation_count() == 1 && root.relation_of(&a) == &rel);
	check("clear relation", root.clear_relation() == 0 && root.relation_count() == 0);

	root.add(&b);
	root.add(&a);
	b.add(&a);
	check("remove_exist_family setup", a.exist_family.size() == 2);
	a.remove_exist_family();
	check("remove_exist_family", a.exist_family.empty() && !has_ptr(root.family, &a) &&
		root.family.size() == 2 && b.family.empty());

	root.add(&a);
	root.add(&b);
	root.add(&c);
	check("clear_family", root.clear_family() == 3 && root.family.empty() &&
		a.exist_family.empty() && b.exist_family.empty() && c.exist_family.empty());
	root.add_global_objects();
	check("add_global_objects safe", root.family.empty());

	root.addMe(&root);
	check("self family allowed", root.family.size() == 1 && has_ptr(root.family, &root));
	check("self clear_family", root.clear_family() == 1 && root.family.empty());
	root.addMe(&root);
	root.remove(&root);
	check("self remove", root.family.empty());
}

static void test_ex_func()
{
	Object o;

	check("ext default count", o.ex_func_count() == 2, std::to_string(o.ex_func_count()));
	check("ext historical typo alias", o.find_ex_func("objec_func") != nullptr &&
		o.find_ex_func("object_func") != nullptr && o.find_ex_func("runcmd") != nullptr);
	check("ext corrected alias runs", o.execute("object_func", (void *)"x") == 0);
	check("ext missing returns -1", o.execute("missing_fn", nullptr) == -1);

	check("add func", o.add("fn0", fn_ret0) && o.find_ex_func("fn0") != nullptr);
	check("add func alias", o.add("aliasfn", fn_ret3, "af") && o.find_ex_func("af") != nullptr);
	check("add func invalid", !o.add("", fn_ret0) && !o.add("x", nullptr));
	g_order.clear();
	check("execute fn0", o.execute("fn0", nullptr) == 0 && g_order.size() == 1 && g_order[0] == "ret0");
	Cmyfunc *fn0 = o.find_ex_func("fn0");
	check("execute increments run count", fn0 != nullptr && fn0->priority == 1 && fn0->order == 0);
	check("execute by alias", o.execute("af", nullptr) == 3);

	int before = o.ex_func_count();
	o.add("rep", fn_ret0);
	o.add("rep", fn_ret7);
	check("add func replace same name+alias", o.ex_func_count() == before + 1 && o.execute("rep", nullptr) == 7);

	o.add("multi", fn_ret0, "m0", 0);
	o.add("multi", fn_ret7, "m7", 10);
	g_order.clear();
	int r = o.execute("multi", nullptr);
	check("add func order high first", g_order.size() == 2 && g_order[0] == "ret7" && g_order[1] == "ret0" &&
		r == 0, "r=" + std::to_string(r));

	o.add("stable", fn_ret0, "s0", 5);
	o.add("stable", fn_ret3, "s3", 5);
	g_order.clear();
	o.execute("stable", nullptr);
	check("add func same order stable", g_order.size() == 2 && g_order[0] == "ret0" && g_order[1] == "ret3");

	check("remove func alias", o.remove_ex_func("m7") == 1 && o.find_ex_func("m7") == nullptr);
	check("remove func by name", o.remove_ex_func("multi") >= 1 && o.find_ex_func("multi") == nullptr);
	check("remove func missing", o.remove_ex_func("nope") == 0);
	check("remove func pair", o.remove_ex_func("stable", "s0") == 1 && o.find_ex_func("s0") == nullptr);
	check("remove func null safe", o.execute("rep", nullptr) == 7);
}

static void test_locator()
{
	CtestNode r("loc-root", "root-alias"), na("alpha", "role-a"), nb("beta", "shared"),
		nc("gamma", "shared"), nd("delta", "role-d");

	r.name = "loc-root";
	r.alias = "root-alias";
	na.name = "alpha"; na.alias = "role-a";
	nb.name = "beta"; nb.alias = "shared";
	nc.name = "gamma"; nc.alias = "shared";
	nd.name = "delta"; nd.alias = "role-d";
	r.add(&na);
	na.add(&nb);
	nb.add(&nd);
	r.add(&nc);
	nd.add(&r);//cycle back to root

	check("locate name self", r.locate_by_name("loc-root") == &r);
	check("locate name deep", r.locate_by_name("alpha") == &na && r.locate_by_name("beta") == &nb &&
		r.locate_by_name("gamma") == &nc && r.locate_by_name("delta") == &nd);
	check("locate name missing", r.locate_by_name("nope") == nullptr);
	check("locate name depth cap", r.locate_by_name("delta", 2) == nullptr && r.locate_by_name("delta", 3) == &nd);
	check("locate alias first", r.locate_by_alias("shared") == &nb);
	check("locate alias", r.locate_by_alias("role-d") == &nd);
	check("locate uuid", r.locate_by_uuid(nb.uuid) == &nb && r.locate_by_uuid(nc.uuid) == &nc);
	check("locate uuid missing", r.locate_by_uuid("deadbeef") == nullptr);
	check("locate id", r.locate_by_id(na.id) == &na && r.locate_by_id(0) == nullptr && r.locate_by_id(-1) == nullptr);
	check("locate where", r.locate_by_where(&r) == &r && r.locate_by_where(&nc) == &nc &&
		r.locate_by_where(nullptr) == nullptr);

	check("locate key uuid", r.locate(nb.uuid) == &nb);
	check("locate key name", r.locate("delta") == &nd);
	check("locate key alias", r.locate("role-d") == &nd);
	check("locate key id", r.locate(std::to_string(na.id)) == &na);
	check("locate key where", r.locate(ptr_key(&nc)) == &nc);
	check("locate key where=", r.locate("where=" + ptr_key(&nc)) == &nc);
	check("locate key @", r.locate("@" + ptr_key(&nc)) == &nc);
	check("locate key missing", r.locate("zzz") == nullptr && r.locate("") == nullptr &&
		r.locate("0xdeadbeef") == nullptr);

	// Precedence: uuid wins over a name that equals that uuid.
	std::string saved_name = nd.name;
	nd.name = nb.uuid;
	check("locate uuid precedence", r.locate(nb.uuid) == &nb);
	nd.name = saved_name;

	CproxyNode px;
	CtestNode px_target("px-target", "px-target");
	px.target = &px_target;
	CtestNode r3("r3", "r3");
	r3.add(&px);
	check("locate where proxy", r3.locate_by_where(&px_target) == &px);
	check("locate key where proxy", r3.locate(ptr_key(&px_target)) == &px);
	std::string pwt = px.where_text();
	check("locate where_text proxy", pwt.find("where=" + ptr_key(&px_target)) != std::string::npos, pwt);
}

static void test_time()
{
	CtestNode a("time-a", "time-a"), b("time-b", "time-b"), root("time-root", "time-root");

	check("time default window", a.in_time(a.start_time) == 1 && a.in_time(a.start_time - 1) == 0);
	check("time set window", a.set_time_window(100, 150, 200) == 0);
	check("time in window", a.in_time(99) == 0 && a.in_time(100) == 1 && a.in_time(150) == 1 &&
		a.in_time(200) == 1 && a.in_time(201) == 0);
	check("time set window invalid", a.set_time_window(300, 200, 100) == -1 && a.start_time == 100);
	check("time tm updated", a.tm_start != nullptr && a.tm_end != nullptr && a.tm_at != nullptr &&
		a.start_time == 100 && a.end_time == 200);
	check("time touch", a.touch_time(150) == 0 && a.at_time == 150 && a.tm_at == &a.tm_at_buf);
	a.touch_time();
	check("time touch now", a.at_time > 1000000000);

	b.set_time_window(100, 120, 200);
	root.add(&a);
	root.add(&b);
	check("time locate key", root.locate_at_time("time-b", 150) == &b && root.locate_at_time("time-b", 250) == nullptr);
	check("time locate uuid", root.locate_at_time(b.uuid, 150) == &b);
	check("time locate at start/end", root.locate_at_time("time-b", 100) == &b && root.locate_at_time("time-b", 200) == &b);
	check("time locate outside", root.locate_at_time("time-a", 50) == nullptr && root.locate_at_time("time-a", 250) == nullptr);
	a.set_time_window(300, 350, 400);
	check("time locate moved", root.locate_at_time("time-a", 150) == nullptr && root.locate_at_time("time-a", 350) == &a);

	CtestNode c("time-c", "time-c");
	check("time default locate_at_time", root.locate_at_time("time-c", c.start_time) == nullptr);//c not in family yet
	root.add(&c);
	check("time default in family", root.locate_at_time("time-c", c.start_time) == &c);

	struct tm tmv;
	memset(&tmv, 0, sizeof(tmv));
	check("time set_time null", a.set_time(nullptr, 1, 1, 2027) == -1);
	check("time set_time", a.set_time(&tmv, 1, 15, 2027, 12, 30, 0) == 0 &&
		tmv.tm_mon == 0 && tmv.tm_mday == 15 && tmv.tm_year == 127 && tmv.tm_hour == 12 && tmv.tm_min == 30);
	check("time cmp_time", a.cmp_time(&tmv, &tmv) == 0);
}

static void test_sort_and_family_order()
{
	CtestNode root("sort-root", "sort-root"), z("zeta", "zeta"), a("alpha", "alpha"), m("mid", "mid");

	root.add(&z);
	root.add(&a);
	root.add(&m);
	check("sort_family count", root.sort_family() == 3);
	Object *first = (Object *)root.family.front();
	check("sort_family default id order", first == &z, first ? first->name : "null");

	root.sort_family_by(cmp_name);
	first = (Object *)root.family.front();
	Object *second = (Object *)(*++root.family.begin());
	Object *third = (Object *)root.family.back();
	check("sort_family_by name order", first == &a && second == &m && third == &z,
		first->name + "/" + second->name + "/" + third->name);
	check("sort_family_by null", root.sort_family_by(nullptr) == 3);
	check("sort_family reverse ledger intact", has_ptr(z.exist_family, &root) && has_ptr(a.exist_family, &root));
}

static void test_actions()
{
	static Action table[] = {
		{ 1, (ACTION_T)1, EatcionRelation::equal, (void *)"a", (char *)"alpha", (char *)"alpha help" },
		{ 1, (ACTION_T)2, EatcionRelation::equal, (void *)"b", (char *)"beta", (char *)"beta help" },
		{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr }
	};
	CtestNode node("action-node", "action-node");

	check("action set", node.set_action(table, 3));
	Action *saved = node.action_table;
	check("action get first", node.get_action((char *)"alpha") == (ACTION_T)1);
	check("action get second", node.get_action((char *)"beta") == (ACTION_T)2);
	check("action table pointer stable", node.action_table == saved && node.get_action((char *)"alpha") == (ACTION_T)1);
	check("action get missing", node.get_action((char *)"nope") == 0);
	ACTION_T out = 0;
	check("action get out", node.get_action((char *)"beta", &out) && out == (ACTION_T)2);
	check("action get out missing", !node.get_action((char *)"nope", &out));
	check("action null guards", node.get_action((char *)nullptr) == 0 && !node.get_action((char *)nullptr, &out));
	check("action relation", node.is_action((ACTION_T)1, (ACTION_T)1, EatcionRelation::equal) &&
		node.is_action((ACTION_T)3, (ACTION_T)1, EatcionRelation::bit_and));
	node.clear_action();
	check("action clear", node.action_table == nullptr && node.get_action((char *)"alpha") == 0);
}

static void test_dispatch()
{
	CtestNode root("dispatch-root", "droot"), child("dispatch-child", "dchild");
	root.add(&child);
	char *argv[] = { (char *)"prog", (char *)"dchild" };

	check("dispatch child", root.dispatch_cmd(2, argv) == 0 && child.cmd_count == 1 && child.last_argc == 1 &&
		child.last_cmd == "dchild", "count=" + std::to_string(child.cmd_count));
	check("dispatch direct", root.dispatch_cmd(2, argv) == 0 && child.cmd_count == 2);
	char *argv_root[] = { (char *)"prog", (char *)"droot" };
	check("dispatch root", root.dispatch_cmd(2, argv_root) == 0 && root.cmd_count == 1);
	char *argv_missing[] = { (char *)"prog", (char *)"missing" };
	check("dispatch missing", root.dispatch_cmd(2, argv_missing) == -1);
	check("dispatch short argc", root.dispatch_cmd(1, argv_root) == 1);

	// cycle must terminate
	child.addMe(&root);
	check("dispatch cycle", root.dispatch_cmd(2, argv_missing) == -1 && root.dispatch_cmd(2, argv) == 0);
	child.removeMe(&root);

	CrunNode leaf("run-leaf", "run-leaf");
	CtestNode plain("run-plain", "run-plain");
	check("runme direct leaf", leaf.dispatch_runme((void *)"none", nullptr) == -2);
	plain.add(&leaf);
	check("runme family hit", plain.dispatch_runme((void *)"ping", nullptr) == 42);
	check("runme family miss", plain.dispatch_runme((void *)"none", nullptr) == -1);
	leaf.addMe(&plain);
	check("runme cycle", leaf.dispatch_runme((void *)"none", nullptr) == -1);

	// self-reference must not recurse forever
	CtestNode self("self", "self");
	self.addMe(&self);
	check("runme self cycle", self.dispatch_runme((void *)"none", nullptr) == -1);
	check("dispatch self cycle", self.dispatch_cmd(2, argv_missing) == -1);
}

static void test_factory_and_payload()
{
	check("factory class count", Object::class_count() >= 2, std::to_string(Object::class_count()));
	Object *made = Object::create_by_name("Cobject");
	check("factory create", made != nullptr && made->name == "Cobject" && made->alias == "object");
	delete made;
	check("factory unknown", Object::create_by_name("NoSuchClass") == nullptr);
	Object *loaded = Object::load_row("Cobject", "persist-name", "fixed-uuid-001", 7,
		"{\"coord\":{\"x\":1.5,\"y\":2.5,\"z\":3.5},\"time\":{\"start\":100,\"at\":150,\"end\":200},\"action\":7}");
	check("factory load_row", loaded != nullptr && loaded->name == "persist-name" &&
		loaded->uuid == "fixed-uuid-001" && loaded->action == 7);
	if (loaded != nullptr)
	{
		check("factory load_row payload", loaded->coord.x == 1.5 && loaded->coord.y == 2.5 &&
			loaded->coord.z == 3.5 && loaded->start_time == 100 && loaded->at_time == 150 &&
			loaded->end_time == 200 && loaded->in_time(150) == 1);
		delete loaded;
	}
	CtestNode root("load-root", "load-root"), c("load-child", "load-child");
	std::map<std::string, Object *> by_uuid;
	std::list<std::string> ids;

	by_uuid[c.uuid] = &c;
	ids.push_back(c.uuid);
	ids.push_back("missing-uuid");
	int missing = 0;
	int loaded_n = root.load_family(ids, by_uuid, &missing);
	check("load_family", loaded_n == 1 && missing == 1 && root.family.size() == 1 && has_ptr(c.exist_family, &root));
	check("payload text", root.payload().find("\"action\"") != std::string::npos, root.payload());
}

int main()
{
	test_identity();
	test_family_add_remove();
	test_ex_func();
	test_locator();
	test_time();
	test_sort_and_family_order();
	test_actions();
	test_dispatch();
	test_factory_and_payload();
	std::printf("OBJECT_CORE pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
