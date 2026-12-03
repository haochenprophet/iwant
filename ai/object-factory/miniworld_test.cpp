// ai/object-factory/miniworld_test.cpp
// Round 017/018: runtime tests of the object world (minimal link).
// Verifies: factory, relation write/read, payload, load_row, relation row loading,
// reverse query, Crelation::who_cmd, relation SQL export.
#include "object/object.h"
#include "object/object_json.h"
#include "object/object_payload.h"
#include "object/object_family.h"
#include "object/object_export.h"
#include "object/object_rows_text.h"
#include "object/object_snapshot.h"
#include "build/build_makefile.h"
#include "math/crc.h"
#include "math/md5.h"
#include "math/sha.h"
#include "file/file.h"
#include "file/fileHash.h"
#include "keywords/keyword_value.h"
#include "keywords/keyword_exec.h"
#include "relation/relation_class.h"
#include "relation/relation_row.h"
#include "relation/relation_sql.h"
#include <cstdio>
#include <string>
#include <list>
#include <map>

static int g_fail = 0;
static int g_checks = 0;
static void check(bool ok, const char *name)
{
	g_checks++;
	if (ok) printf("PASS %s\n", name);
	else { printf("FAIL %s\n", name); g_fail++; }
}


static void check_crc(const char *name, unsigned long got, unsigned long expect)
{
	g_checks++;
	if (got == expect) printf("PASS %s\n", name);
	else { printf("FAIL %s got=0x%lX expect=0x%lX\n", name, got, expect); g_fail++; }
}


static Ckeyword_node *mk_num(const char *v)
{
	Ckeyword_node *n = new Ckeyword_node();
	n->kind = "Number";
	n->value = v;
	return n;
}

static Ckeyword_node *mk_bin(const char *op, Ckeyword_node *a, Ckeyword_node *b)
{
	Ckeyword_node *n = new Ckeyword_node();
	n->kind = "Binary";
	n->value = op;
	n->add(a);
	n->add(b);
	return n;
}

int main()
{
	Object *a = Object::create_by_name("Cobject");
	check(a != nullptr, "factory creates Cobject");
	if (a == nullptr) return 1;

	check(a->name.find("Cobject") == 0, "name set by my_init");
	check(Object::class_count() >= 2, "class registry has Cobject + Crelation");

	a->coord.x = 1.5; a->coord.y = -2; a->coord.z = 3;
	a->start_time = 10; a->at_time = 20; a->end_time = 30;
	a->action = 5;

	std::string p = a->payload();
	n_object_payload::PayloadState st;
	check(n_object_payload::payload_parse(p, st), "payload parses");
	check(st.x == 1.5 && st.y == -2 && st.z == 3, "payload coord");
	check(st.start == 10 && st.at == 20 && st.end == 30, "payload time");

	Object *b = Object::create_by_name("Cobject");
	check(b != nullptr, "second instance");

	// Round 018: rows carry uuids, so the source/target uuids must be deterministic here
	a->uuid = "U-A";
	b->uuid = "U-B";
	Orelation r;
	r.set(b, RelationType::code);
	check(a->add_relation(b, &r) == 0, "add_relation ok");
	check(a->relation_count() == 1, "relation_count == 1");
	check(a->relation_of(b) != nullptr, "relation_of finds target");
	check(a->relation_of(b, RelationType::code) != nullptr, "relation_of by type");
	check(a->relation_of(b, RelationType::time) == nullptr, "type filter rejects");

	Object *c = Object::load_row("Cobject", "Loaded", "U-LOAD-1", 7, p.c_str());
	check(c != nullptr, "load_row creates");
	if (c != nullptr)
	{
		check(c->name == "Loaded", "load_row name");
		check(c->uuid == "U-LOAD-1", "load_row uuid");
		check((unsigned long long)c->action == 7, "load_row action");
		check(c->coord.x == 1.5 && c->at_time == 20, "load_row payload state");
	}

	Object *missing = Object::load_row("Cno_such_class", "x", "U", 0, nullptr);
	check(missing == nullptr, "unknown class returns nullptr");

	// ---- Round 018: relation rows -> attach_rows
	Crelation *rel = (Crelation *)Object::create_by_name("Crelation");
	check(rel != nullptr, "factory creates Crelation");
	if (rel != nullptr)
	{
		std::map<std::string, Object *> by_uuid;
		by_uuid["U-A"] = a;
		by_uuid["U-B"] = b;

		std::list<n_relation::RelationRow> rows;
		rows.push_back(n_relation::RelationRow("U-A", "code", "U-B"));
		rows.push_back(n_relation::RelationRow("U-A", "human", "U-MISS"));
		rows.push_back(n_relation::RelationRow("U-A", "bogus", "U-B"));

		int miss = 0;
		int attached = rel->attach_rows(a, rows, by_uuid, &miss);
		check(attached == 1, "attach_rows attached 1");
		check(miss == 2, "attach_rows missing 2 (bad target + bad type)");
		check(a->relation_count() == 2, "source has original + attached relation");
		check(a->relation_of(b, RelationType::code) != nullptr, "attached relation readable");

		// reverse query: who points to b inside a's subtree
		Object *src = a->relation_source(b, RelationType::code);
		check(src == a, "relation_source finds source");

		// who_cmd on a command object that owns the relation
		Crelation *rel2 = (Crelation *)Object::create_by_name("Crelation");
		check(rel2 != nullptr, "second Crelation");
		if (rel2 != nullptr)
		{
			Object *t = Object::create_by_name("Cobject");
			rel2->addMe(t);
			Orelation r2;
			r2.set(t, RelationType::code);
			rel2->add_relation(t, &r2);
			rel2->s_target = t->name;
			rel2->s_type = "code";
			check(rel2->who_cmd() == 0, "who_cmd prints reverse relation");
			check(rel2->to_sql() == 0, "to_sql emits INSERT");
			rel2->clear();//B4: Object has no virtual dtor, delete via derived pointer warns
		}
		rel->clear();//B4: same as above; test leaks intentionally
	}


	// ---- Round 019: family rows -> load_family
	Object *parent = Object::create_by_name("Cobject");
	Object *c1 = Object::create_by_name("Cobject");
	Object *c2 = Object::create_by_name("Cobject");
	Object *c3 = Object::create_by_name("Cobject");
	check(parent != nullptr && c1 != nullptr && c2 != nullptr && c3 != nullptr, "family fixtures");
	if (parent != nullptr && c1 != nullptr && c2 != nullptr && c3 != nullptr)
	{
		parent->uuid = "P-1";
		c1->uuid = "C-1";
		c2->uuid = "C-2";
		c3->uuid = "C-3";

		std::map<std::string, Object *> kids;
		kids["C-1"] = c1;
		kids["C-2"] = c2;

		std::list<std::string> order;
		order.push_back("C-1");
		order.push_back("C-2");
		order.push_back("C-9");

		int fmiss = 0;
		int n = parent->load_family(order, kids, &fmiss);
		check(n == 2, "load_family attaches 2");
		check(fmiss == 1, "load_family missing 1");
		check(parent->family.size() == 2, "parent family size 2");
		check((Object *)parent->family.front() == c1, "family order keeps c1 first");
		check(c1->exist_family.size() == 1, "child registered in exist_family");

		std::list<n_object_family::FamilyRow> fr;
		fr.push_back(n_object_family::FamilyRow("C-1", "C-2"));
		fr.push_back(n_object_family::FamilyRow("C-2", "C-3"));
		fr.push_back(n_object_family::FamilyRow("C-3", ""));
		std::list<std::string> fo;
		check(n_object_family::order_children("C-1", fr, fo) == 3, "order_children runtime");
		check(fo.front() == "C-1" && fo.back() == "C-3", "order_children order");
	}


	// ---- Round 021: merge chain rows -> order_children -> load_family -> export
	{
		Object *p2 = Object::create_by_name("Cobject");
		Object *f1 = Object::create_by_name("Cobject");
		Object *f2 = Object::create_by_name("Cobject");
		Object *f3 = Object::create_by_name("Cobject");
		check(p2 && f1 && f2 && f3, "chain fixtures");
		if (p2 && f1 && f2 && f3)
		{
			p2->uuid = "P-2"; f1->uuid = "F-1"; f2->uuid = "F-2"; f3->uuid = "F-3";

			std::list<n_object_family::FamilyRow> rows;
			rows.push_back(n_object_family::FamilyRow("F-1", "F-2"));
			rows.push_back(n_object_family::FamilyRow("F-2", "F-3"));
			rows.push_back(n_object_family::FamilyRow("F-3", ""));

			std::list<std::string> ord;
			check(n_object_family::order_children("F-1", rows, ord) == 3, "chain order 3");

			std::map<std::string, Object *> m;
			m["F-1"] = f1; m["F-2"] = f2; m["F-3"] = f3;
			int miss2 = 0;
			check(p2->load_family(ord, m, &miss2) == 3, "chain attach 3");
			check(miss2 == 0, "chain no missing");

			std::list<Object *> seq;
			for (std::list<void *>::iterator it = p2->family.begin(); it != p2->family.end(); ++it)
				seq.push_back((Object *)(*it));
			check(seq.size() == 3, "chain family size 3");
			check(seq.front() == f1 && seq.back() == f3, "chain family order f1..f3");

			// export family edges back to rows and re-order
			std::list<n_object_family::FamilyRow> back;
			std::list<Object *>::iterator s = seq.begin();
			for (; s != seq.end(); ++s)
			{
				std::list<Object *>::iterator nx = s; ++nx;
				back.push_back(n_object_family::FamilyRow((*s)->uuid.c_str(),
					(nx != seq.end()) ? (*nx)->uuid.c_str() : ""));
			}
			std::list<std::string> ord2;
			check(n_object_family::order_children("F-1", back, ord2) == 3, "chain re-export order 3");
			check(ord2 == ord, "chain re-export equals original order");

			// missing middle: F-2 not in map
			Object *p3 = Object::create_by_name("Cobject");
			Object *g1 = Object::create_by_name("Cobject");
			Object *g3 = Object::create_by_name("Cobject");
			p3->uuid = "P-3"; g1->uuid = "G-1"; g3->uuid = "G-3";
			std::map<std::string, Object *> m2;
			m2["G-1"] = g1; m2["G-3"] = g3;
			std::list<n_object_family::FamilyRow> rows2;
			rows2.push_back(n_object_family::FamilyRow("G-1", "G-2"));
			rows2.push_back(n_object_family::FamilyRow("G-2", "G-3"));
			rows2.push_back(n_object_family::FamilyRow("G-3", ""));
			std::list<std::string> ord3;
			n_object_family::order_children("G-1", rows2, ord3);
			int miss3 = 0;
			check(p3->load_family(ord3, m2, &miss3) == 2, "missing middle attaches 2");
			check(miss3 == 1, "missing middle counted 1");
			std::list<void *>::iterator fit = p3->family.begin();
			Object *first = fit != p3->family.end() ? (Object *)(*fit) : nullptr;
			check(first == g1, "missing middle keeps first");
		}
	}


	// ---- Round 022: export -> load -> export (write side closure)
	{
		Object *ea = Object::create_by_name("Cobject");
		Object *eb = Object::create_by_name("Cobject");
		Object *m1 = Object::create_by_name("Cobject");
		Object *m2 = Object::create_by_name("Cobject");
		check(ea && eb && m1 && m2, "export fixtures");
		if (ea && eb && m1 && m2)
		{
			ea->uuid = "X-1"; eb->uuid = "X-2"; m1->uuid = "Y-1"; m2->uuid = "Y-2";
			Orelation er; er.set(eb, RelationType::code); ea->add_relation(eb, &er);
			ea->addMe(m1); ea->addMe(m2);

			std::list<n_relation::RelationRow> rr;
			check(n_object_export::export_relations(ea, rr) == 1, "export relations 1");
			check(rr.front().uuid == "X-1" && rr.front().type == "code" && rr.front().value_uuid == "X-2", "export relation row shape");

			std::list<n_object_family::FamilyRow> fr;
			check(n_object_export::export_family(ea, fr) == 2, "export family 2");
			check(fr.front().uuid == "Y-1" && fr.front().nextsibling == "Y-2", "family edge first");
			check(fr.back().uuid == "Y-2" && fr.back().nextsibling.empty(), "family edge last");

			Object *ea2 = Object::create_by_name("Cobject");
			ea2->uuid = "X-1";
			std::map<std::string, Object *> by;
			by["X-2"] = eb;
			Crelation *erel = (Crelation *)Object::create_by_name("Crelation");
			int miss = 0;
			check(erel->attach_rows(ea2, rr, by, &miss) == 1, "reload relation 1");

			std::list<std::string> ord;
			n_object_family::order_children("Y-1", fr, ord);
			std::map<std::string, Object *> kids;
			kids["Y-1"] = m1; kids["Y-2"] = m2;
			int fmiss = 0;
			check(ea2->load_family(ord, kids, &fmiss) == 2, "reload family 2");

			std::list<n_relation::RelationRow> rr2;
			n_object_export::export_relations(ea2, rr2);
			check(rr2.size() == 1 && rr2.front().uuid == rr.front().uuid && rr2.front().value_uuid == rr.front().value_uuid, "relations export round-trip");

			std::list<n_object_family::FamilyRow> fr2;
			n_object_export::export_family(ea2, fr2);
			check(fr2.size() == 2, "family export round-trip size");
			check(fr2.front().uuid == fr.front().uuid && fr2.front().nextsibling == fr.front().nextsibling, "family edge round-trip");
		}
	}


	// ---- Round 023: object row SQL + family full-list round-trip
	{
		Object *oa = Object::create_by_name("Cobject");
		Object *ob = Object::create_by_name("Cobject");
		Object *k1 = Object::create_by_name("Cobject");
		Object *k2 = Object::create_by_name("Cobject");
		if (oa && ob && k1 && k2)
		{
			oa->uuid = "Z-1"; ob->uuid = "Z-2"; k1->uuid = "W-1"; k2->uuid = "W-2";
			oa->name = "NodeA";
			oa->action = 9;
			Orelation zr; zr.set(ob, RelationType::code); oa->add_relation(ob, &zr);
			oa->addMe(k1); oa->addMe(k2);

			std::string sql = n_object_export::export_object_sql(oa, "Cobject");
			check(sql.find("INSERT INTO organization") == 0, "object row sql prefix");
			check(sql.find("'Z-1','NodeA','node','Cobject',9,") != std::string::npos, "object row fields");

			std::list<n_object_family::FamilyRow> fr;
			n_object_export::export_family(oa, fr);

			Object *oa2 = Object::create_by_name("Cobject");
			oa2->uuid = "Z-1";
			std::map<std::string, Object *> km;
			km["W-1"] = k1; km["W-2"] = k2;
			std::list<std::string> ord;
			n_object_family::order_children("W-1", fr, ord);
			int fm = 0;
			check(oa2->load_family(ord, km, &fm) == 2, "full-list reload 2");

			std::list<n_object_family::FamilyRow> fr2;
			check(n_object_export::export_family(oa2, fr2) == 2, "full-list export 2");
			check(fr2.size() == fr.size(), "full-list size equal");

			bool same = (fr.size() == fr2.size());
			std::list<n_object_family::FamilyRow>::iterator i1 = fr.begin(), i2 = fr2.begin();
			for (; same && i1 != fr.end() && i2 != fr2.end(); ++i1, ++i2)
			{
				if (i1->uuid != i2->uuid || i1->nextsibling != i2->nextsibling) same = false;
			}
			check(same, "full-list entry-by-entry equal");

			std::list<n_relation::RelationRow> rr;
			n_object_export::export_relations(oa, rr);
			check(rr.size() == 1 && rr.front().uuid == "Z-1" && rr.front().value_uuid == "Z-2", "object row relation attached");
		}
	}


	// ---- Round 026: Ctext runtime (identity-only class)
	{
		Object *t1 = Object::create_by_name("Ctext");
		check(t1 != nullptr, "factory creates Ctext");
		if (t1)
		{
			check(t1->name == "Ctext", "Ctext name");
			check(t1->alias == "text", "Ctext alias");
			t1->coord.x = 4; t1->action = 3;
			std::string tp = t1->payload();
			n_object_payload::PayloadState ts;
			check(n_object_payload::payload_parse(tp, ts) && ts.x == 4, "Ctext payload round-trip");
			Object *t2 = Object::load_row("Ctext", "LoadedText", "T-1", 3, tp.c_str());
			check(t2 != nullptr && t2->name == "LoadedText", "Ctext load_row");
			check(Object::class_count() >= 4, "registry has object/iwant/relation/text");
		}
	}


	// ---- Round 027: Cbuild runtime (action-table only class)
	{
		Object *b1 = Object::create_by_name("Cbuild");
		check(b1 != nullptr, "factory creates Cbuild");
		if (b1)
		{
			check(b1->name == "Cbuild" && b1->alias == "build", "Cbuild identity");
			b1->coord.y = 7; b1->action = 11;
			n_object_payload::PayloadState bs;
			check(n_object_payload::payload_parse(b1->payload(), bs) && bs.y == 7, "Cbuild payload round-trip");
			Object *b2 = Object::load_row("Cbuild", "LoadedBuild", "B-1", 11, b1->payload().c_str());
			check(b2 != nullptr && b2->name == "LoadedBuild", "Cbuild load_row");
		}
	}


	// ---- Round 028: worker runtime (Cbuild_makefile behavior)
	{
		Object *w1 = Object::create_by_name("Cbuild_makefile");
		check(w1 != nullptr, "factory creates Cbuild_makefile");
		if (w1 != nullptr)
		{
			check(w1->name == "Cbuild_makefile", "worker identity");

			Cbuild_makefile *mk = (Cbuild_makefile *)w1;
			mk->add_define("CC=g++");
			check(mk->define_list.size() == 1 && mk->define_list.front() == "CC=g++", "worker add_define");

			Cmakefile_block blk;
			blk.targets = "all"; blk.dependents = "app"; blk.commands = "$(CC) -o app main.cpp";
			mk->add_block(blk);
			check(mk->block_list.size() == 1 && mk->block_list.front().targets == "all", "worker add_block");

			w1->coord.z = 9;
			n_object_payload::PayloadState ws;
			check(n_object_payload::payload_parse(w1->payload(), ws) && ws.z == 9, "worker payload round-trip");

			Object *w2 = Object::load_row("Cbuild_makefile", "LoadedMk", "M-1", 2, w1->payload().c_str());
			check(w2 != nullptr && w2->name == "LoadedMk", "worker load_row");
		}
	}


	// ---- Round 034: 40 mechanically registered deploy classes
	{
		Object *d1 = Object::create_by_name("Cdeploy_car");
		Object *d2 = Object::create_by_name("Cdeploy_missile");
		check(d1 != nullptr, "deploy_car constructible");
		check(d2 != nullptr, "deploy_missile constructible");
		if (d1 != nullptr) check(d1->name == "Cdeploy_car", "deploy_car identity");
		check(Object::class_count() >= 46, "registry grew to 46+ (6 base + 40 deploy)");
	}


	// ---- Round 036: verb class runtime (Ccrc real computation)
	{
		Object *co = Object::create_by_name("Ccrc");
		check(co != nullptr, "factory creates Ccrc");
		if (co != nullptr)
		{
			Ccrc *crc = (Ccrc *)co;
			uint8_t data[] = { '1','2','3','4','5','6','7','8','9' };
			check(crc->crc32(data, 9) == 0xCBF43926u, "crc32 check vector");
			check(crc->crc16_modbus(data, 9) == 0x4B37, "crc16_modbus check vector");
			check(crc->crc8_maxim(data, 9) == 0xA1, "crc8_maxim check vector");
			uint32_t out = 0;
			check(crc->execute((char *)"crc32", data, 9, &out) == 0 && out == 0xCBF43926u, "execute dispatch crc32");
			check(crc->execute((char *)"no_such", data, 9, &out) == -1, "execute unknown returns -1");
		}
	}


	// ---- Round 037: CRC vector matrix (standard check values for "123456789")
	{
		Object *co = Object::create_by_name("Ccrc");
		Ccrc *crc = (Ccrc *)co;
		uint8_t d[] = { '1','2','3','4','5','6','7','8','9' };
		check_crc("crc4_itu",       crc->crc4_itu(d, 9),       0x7UL);
		check_crc("crc5_itu",       crc->crc5_itu(d, 9),       0x07UL);
		check_crc("crc6_itu",       crc->crc6_itu(d, 9),       0x06UL);
		check_crc("crc7_mmc",       crc->crc7_mmc(d, 9),       0x75UL);
		check_crc("crc8",           crc->crc8(d, 9),           0xF4UL);
		check_crc("crc8_itu",       crc->crc8_itu(d, 9),       0xA1UL);
		check_crc("crc8_rohc",      crc->crc8_rohc(d, 9),      0xD0UL);
		check_crc("crc16_ibm",      crc->crc16_ibm(d, 9),      0xBB3DUL);
		check_crc("crc16_usb",      crc->crc16_usb(d, 9),      0xB4C8UL);
		check_crc("crc16_ccitt",    crc->crc16_ccitt(d, 9),    0x2189UL);
		check_crc("crc16_ccitt_false", crc->crc16_ccitt_false(d, 9), 0x29B1UL);
		check_crc("crc16_x25",      crc->crc16_x25(d, 9),      0x906EUL);
		check_crc("crc16_xmodem",   crc->crc16_xmodem(d, 9),   0x31C3UL);
		check_crc("crc16_dnp",      crc->crc16_dnp(d, 9),      0xEA82UL);
		check_crc("crc32_mpeg_2",   crc->crc32_mpeg_2(d, 9),   0x0376E6E7UL);
	}


	// ---- Round 038: CRC closure + MD5/SHA standard digests
	{
		Ccrc *crc = (Ccrc *)Object::create_by_name("Ccrc");
		uint8_t d[] = { '1','2','3','4','5','6','7','8','9' };
		check_crc("crc5_epc",   crc->crc5_epc(d, 9),   0x00UL);
		check_crc("crc5_usb",   crc->crc5_usb(d, 9),   0x19UL);
		check_crc("crc16_maxim",crc->crc16_maxim(d, 9),0x44C2UL);

		Cmd5 *md = (Cmd5 *)Object::create_by_name("Cmd5");
		check(md != nullptr, "factory creates Cmd5");
		if (md != nullptr)
		{
			uint8_t md5out[16] = { 0 };
			md->str((char *)"abc", md5out, 16);
			const uint8_t md5exp[16] = { 0x90,0x01,0x50,0x98,0x3c,0xd2,0x4f,0xb0,0xd6,0x96,0x3f,0x7d,0x28,0xe1,0x7f,0x72 };
			check(memcmp(md5out, md5exp, 16) == 0, "md5(abc) standard digest");

			md->str((char *)"abc");
			check(memcmp(md->md5_result, md5exp, 16) == 0, "md5(abc) one-shot result");
		}

	}


	// ---- Round 039: file package runtime (real filesystem)
	{
		Cfile f;
		check(f.is_exist((char *)"E:\\github\\iwant\\README.md") == 1, "is_exist finds README");
		check(f.is_exist((char *)"E:\\github\\iwant\\no_such_file_xyz.bin") == 0, "is_exist missing returns 0");
		check(f.is_exist(nullptr) == -1, "is_exist null returns -1");
		check(f.f_size((char *)"E:\\github\\iwant\\README.md") > 0, "f_size README > 0");
	}


	// ---- Round 040: SHA family standard digests (abc)
	{
		Csha *sha = (Csha *)Object::create_by_name("Csha");
		check(sha != nullptr, "factory creates Csha");
		if (sha != nullptr)
		{
			uint8_t o256[32] = { 0 };
			sha->sha256((const uint8_t *)"abc", 3, o256);
			const uint8_t e256[32] = { 0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,
				0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad };
			check(memcmp(o256, e256, 32) == 0, "sha256(abc) standard digest");

			uint8_t o224[28] = { 0 };
			sha->sha224((const uint8_t *)"abc", 3, o224);
			const uint8_t e224[28] = { 0x23,0x09,0x7d,0x22,0x34,0x05,0xd8,0x22,0x86,0x42,0xa4,0x77,0xbd,0xa2,0x55,0xb3,
				0x2a,0xad,0xbc,0xe4,0xbd,0xa0,0xb3,0xf7,0xe3,0x6c,0x9d,0xa7 };
			check(memcmp(o224, e224, 28) == 0, "sha224(abc) standard digest");

			uint8_t o384[48] = { 0 };
			sha->sha384((const uint8_t *)"abc", 3, o384);
			const uint8_t e384[48] = { 0xcb,0x00,0x75,0x3f,0x45,0xa3,0x5e,0x8b,0xb5,0xa0,0x3d,0x69,0x9a,0xc6,0x50,0x07,
				0x27,0x2c,0x32,0xab,0x0e,0xde,0xd1,0x63,0x1a,0x8b,0x60,0x5a,0x43,0xff,0x5b,0xed,
				0x80,0x86,0x07,0x2b,0xa1,0xe7,0xcc,0x23,0x58,0xba,0xec,0xa1,0x34,0xc8,0x25,0xa7 };
			check(memcmp(o384, e384, 48) == 0, "sha384(abc) standard digest");

			uint8_t o512[64] = { 0 };
			sha->sha512((const uint8_t *)"abc", 3, o512);
			const uint8_t e512[64] = { 0xdd,0xaf,0x35,0xa1,0x93,0x61,0x7a,0xba,0xcc,0x41,0x73,0x49,0xae,0x20,0x41,0x31,
				0x12,0xe6,0xfa,0x4e,0x89,0xa9,0x7e,0xa2,0x0a,0x9e,0xee,0xe6,0x4b,0x55,0xd3,0x9a,
				0x21,0x92,0x99,0x2a,0x27,0x4f,0xc1,0xa8,0x36,0xba,0x3c,0x23,0xa3,0xfe,0xeb,0xbd,
				0x45,0x4d,0x44,0x23,0x64,0x3c,0xe8,0x0e,0x2a,0x9a,0xc9,0x4f,0xa5,0x4c,0xa4,0x9f };
			check(memcmp(o512, e512, 64) == 0, "sha512(abc) standard digest");
		}
	}


	// ---- Round 041: file write -> read -> compare -> delete
	{
		Cfile f;
		const char *path = "E:\\github\\iwant\\ai\\object-factory\\tmp_roundtrip_041.txt";
		const char *payload = "iwant-roundtrip-041";
		size_t len = strlen(payload);

		size_t n = f.f_write((char *)path, (void *)payload, len);
		check(n == len, "f_write bytes");
		check(f.is_exist((char *)path) == 1, "written file exists");
		check(f.f_size((char *)path) == len, "f_size matches");

		check(f.f_read((char *)path) == 0, "f_read ok");
		check(f.size == len, "f_read size");
		check(std::string(f.addr, f.size) == std::string(payload), "f_read content equals write");

		check(f.rm((char *)path) == 0, "rm deletes file");
		check(f.is_exist((char *)path) == 0, "file gone");
	}


	// ---- Round 042: sha256(file) vs sha256(memory) + atomic write
	{
		const char *readme = "E:\\github\\iwant\\README.md";
		Cfile f;
		check(f.f_read((char *)readme) == 0, "read file into memory");
		uint8_t mem[32] = { 0 };
		Csha sb;
		sb.sha256((const uint8_t *)f.addr, f.size, mem);

		// Round 062: file hashing lives in the file package (independent implementation)
		char hex[65] = { 0 };
		check(CfileHash::sha256_hex((char *)readme, hex, sizeof(hex)) == 0, "fileHash sha256_hex ok");
		std::string mem_hex;
		char b2[4];
		for (int i = 0; i < 32; ++i) { snprintf(b2, sizeof(b2), "%02x", mem[i]); mem_hex += b2; }
		check(mem_hex == std::string(hex), "fileHash hex == sha256(memory)");

		const char *path2 = "E:\\github\\iwant\\ai\\object-factory\\tmp_atomic_042.txt";
		const char *payload = "iwant-atomic-042";
		size_t len = strlen(payload);
		Cfile g;
		check(g.f_write_atomic((char *)path2, (void *)payload, len) == 0, "f_write_atomic ok");
		check(g.is_exist((char *)path2) == 1, "atomic file exists");
		check(g.f_read((char *)path2) == 0 && std::string(g.addr, g.size) == std::string(payload), "atomic content equal");
		check(g.rm((char *)path2) == 0, "atomic cleanup");
	}


	// ---- Round 043: object -> disk -> object (no database)
	{
		Object *src = Object::create_by_name("Cobject");
		check(src != nullptr, "persist fixture");
		if (src != nullptr)
		{
			src->uuid = "P-043";
			src->name = "PersistNode";
			src->coord.x = 12.5; src->coord.y = -3; src->coord.z = 4;
			src->start_time = 100; src->at_time = 200; src->end_time = 300;
			src->action = 42;

			const char *sqlPath = "E:\\github\\iwant\\ai\\object-factory\\tmp_obj_043.sql";
			const char *jsonPath = "E:\\github\\iwant\\ai\\object-factory\\tmp_obj_043.json";
			Cfile io;

			std::string sql = n_object_export::export_object_sql(src, "Cobject");
			check(io.f_write((char *)sqlPath, (void *)sql.c_str(), sql.size()) == sql.size(), "write object row");
			check(io.f_read((char *)sqlPath) == 0 && std::string(io.addr, io.size) == sql, "read back object row");

			std::string payload = src->payload();
			check(io.f_write((char *)jsonPath, (void *)payload.c_str(), payload.size()) == payload.size(), "write payload");
			check(io.f_read((char *)jsonPath) == 0 && std::string(io.addr, io.size) == payload, "read back payload");

			Object *rebuilt = Object::load_row("Cobject", "PersistNode", "P-043", 42, std::string(io.addr, io.size).c_str());
			check(rebuilt != nullptr, "load_row rebuilds");
			if (rebuilt != nullptr)
			{
				check(rebuilt->coord.x == 12.5 && rebuilt->coord.y == -3 && rebuilt->coord.z == 4, "rebuilt coord");
				check(rebuilt->start_time == 100 && rebuilt->at_time == 200 && rebuilt->end_time == 300, "rebuilt time");
				check((unsigned long long)rebuilt->action == 42, "rebuilt action");
			}

			io.rm((char *)sqlPath);
			io.rm((char *)jsonPath);
			check(!io.is_exist((char *)sqlPath) && !io.is_exist((char *)jsonPath), "persist cleanup");
		}
	}


	// ---- Round 044: graph rows -> text file -> parse -> rebuild
	{
		Object *ga = Object::create_by_name("Cobject");
		Object *gb = Object::create_by_name("Cobject");
		Object *gm1 = Object::create_by_name("Cobject");
		Object *gm2 = Object::create_by_name("Cobject");
		check(ga && gb && gm1 && gm2, "graph fixtures");
		if (ga && gb && gm1 && gm2)
		{
			ga->uuid = "G-A"; gb->uuid = "G-B"; gm1->uuid = "G-M1"; gm2->uuid = "G-M2";
			Orelation gr; gr.set(gb, RelationType::code); ga->add_relation(gb, &gr);
			ga->addMe(gm1); ga->addMe(gm2);

			std::list<n_relation::RelationRow> rels;
			std::list<n_object_family::FamilyRow> fams;
			n_object_export::export_relations(ga, rels);
			n_object_export::export_family(ga, fams);

			std::string text = n_object_text::rows_to_text(rels, fams);
			const char *gpath = "E:\\github\\iwant\\ai\\object-factory\\tmp_graph_044.txt";
			Cfile io;
			check(io.f_write((char *)gpath, (void *)text.c_str(), text.size()) == text.size(), "graph write");
			check(io.f_read((char *)gpath) == 0, "graph read");
			std::string back(io.addr, io.size);
			check(back == text, "graph text equal");

			std::list<n_relation::RelationRow> rels2;
			std::list<n_object_family::FamilyRow> fams2;
			check(n_object_text::rows_from_text(back, rels2, fams2), "graph parse");
			check(rels2.size() == 1 && rels2.front().value_uuid == "G-B", "graph relation row");
			check(fams2.size() == 2 && fams2.front().uuid == "G-M1", "graph family rows");

			Object *ga2 = Object::create_by_name("Cobject");
			ga2->uuid = "G-A";
			Crelation *rel = (Crelation *)Object::create_by_name("Crelation");
			std::map<std::string, Object *> by;
			by["G-B"] = gb;
			check(rel->attach_rows(ga2, rels2, by) == 1, "graph rebuild relation");
			std::list<std::string> ord;
			n_object_family::order_children("G-M1", fams2, ord);
			std::map<std::string, Object *> kids;
			kids["G-M1"] = gm1; kids["G-M2"] = gm2;
			check(ga2->load_family(ord, kids) == 2, "graph rebuild family");

			std::list<n_relation::RelationRow> rels3;
			std::list<n_object_family::FamilyRow> fams3;
			n_object_export::export_relations(ga2, rels3);
			n_object_export::export_family(ga2, fams3);
			check(n_object_text::rows_to_text(rels3, fams3) == text, "graph re-export equal");

			io.rm((char *)gpath);
			check(!io.is_exist((char *)gpath), "graph cleanup");
		}
	}


	// ---- Round 045: world snapshot (objects + relations + family) -> disk -> rebuild
	{
		Object *wa = Object::create_by_name("Cobject");
		Object *wb = Object::create_by_name("Cobject");
		Object *wc = Object::create_by_name("Cobject");
		check(wa && wb && wc, "world fixtures");
		if (wa && wb && wc)
		{
			wa->uuid = "W-A"; wb->uuid = "W-B"; wc->uuid = "W-C";
			wa->name = "WorldA"; wb->name = "WorldB"; wc->name = "WorldC";
			wa->coord.x = 1; wa->action = 5;
			Orelation wr; wr.set(wb, RelationType::code); wa->add_relation(wb, &wr);
			wa->addMe(wb); wa->addMe(wc);

			std::list<n_object_snapshot::ObjRecord> objs;
			Object *all[3] = { wa, wb, wc };
			for (int i = 0; i < 3; ++i)
			{
				n_object_snapshot::ObjRecord rec;
				rec.uuid = all[i]->uuid; rec.name = all[i]->name;
				rec.class_name = "Cobject"; rec.action = (unsigned long long)all[i]->action;
				rec.payload = all[i]->payload();
				objs.push_back(rec);
			}
			std::list<n_relation::RelationRow> rels;
			n_object_export::export_relations(wa, rels);
			std::list<n_object_snapshot::FamRow> fams;
			std::list<Object *> seq;
			for (std::list<void *>::iterator it = wa->family.begin(); it != wa->family.end(); ++it) seq.push_back((Object *)(*it));
			for (std::list<Object *>::iterator s = seq.begin(); s != seq.end(); ++s)
			{
				std::list<Object *>::iterator nx = s; ++nx;
				fams.push_back(n_object_snapshot::FamRow(wa->uuid.c_str(), (*s)->uuid.c_str(), (nx != seq.end()) ? (*nx)->uuid.c_str() : ""));
			}

			std::string text = n_object_snapshot::snapshot_to_text(objs, rels, fams);
			const char *wpath = "E:\\github\\iwant\\ai\\object-factory\\tmp_world_045.txt";
			Cfile io;
			check(io.f_write((char *)wpath, (void *)text.c_str(), text.size()) == text.size(), "world write");
			check(io.f_read((char *)wpath) == 0 && std::string(io.addr, io.size) == text, "world text equal");

			std::list<n_object_snapshot::ObjRecord> objs2;
			std::list<n_relation::RelationRow> rels2;
			std::list<n_object_snapshot::FamRow> fams2;
			check(n_object_snapshot::snapshot_from_text(std::string(io.addr, io.size), objs2, rels2, fams2), "world parse");
			check(objs2.size() == 3 && rels2.size() == 1 && fams2.size() == 2, "world record counts");

			std::map<std::string, Object *> by;
			for (std::list<n_object_snapshot::ObjRecord>::iterator it = objs2.begin(); it != objs2.end(); ++it)
				by[it->uuid] = Object::load_row(it->class_name.c_str(), it->name.c_str(), it->uuid.c_str(), it->action, it->payload.c_str());
			check(by.size() == 3 && by["W-A"] != nullptr && by["W-B"] != nullptr && by["W-C"] != nullptr, "world rebuild objects");
			check(by["W-A"]->coord.x == 1, "world rebuild payload");

			Crelation *rel = (Crelation *)Object::create_by_name("Crelation");
			check(rel->attach_rows(by["W-A"], rels2, by) == 1, "world rebuild relation");

			std::list<n_object_family::FamilyRow> fchain;
			std::set<std::string> nexts;
			for (std::list<n_object_snapshot::FamRow>::iterator it = fams2.begin(); it != fams2.end(); ++it)
			{
				fchain.push_back(n_object_family::FamilyRow(it->uuid.c_str(), it->nextsibling.c_str()));
				if (!it->nextsibling.empty()) nexts.insert(it->nextsibling);
			}
			std::string head;
			for (std::list<n_object_family::FamilyRow>::iterator it = fchain.begin(); it != fchain.end(); ++it)
				if (nexts.count(it->uuid) == 0) { head = it->uuid; break; }
			std::list<std::string> ord;
			n_object_family::order_children(head.c_str(), fchain, ord);
			check(by["W-A"]->load_family(ord, by) == 2, "world rebuild family");

			std::list<n_object_snapshot::ObjRecord> objs3;
			for (int i = 0; i < 3; ++i)
			{
				Object *o = by[all[i]->uuid];
				n_object_snapshot::ObjRecord rec;
				rec.uuid = o->uuid; rec.name = o->name; rec.class_name = "Cobject";
				rec.action = (unsigned long long)o->action; rec.payload = o->payload();
				objs3.push_back(rec);
			}
			std::list<n_relation::RelationRow> rels3;
			n_object_export::export_relations(by["W-A"], rels3);
			std::list<n_object_snapshot::FamRow> fams3;
			std::list<Object *> seq3;
			for (std::list<void *>::iterator it = by["W-A"]->family.begin(); it != by["W-A"]->family.end(); ++it) seq3.push_back((Object *)(*it));
			for (std::list<Object *>::iterator s = seq3.begin(); s != seq3.end(); ++s)
			{
				std::list<Object *>::iterator nx = s; ++nx;
				fams3.push_back(n_object_snapshot::FamRow("W-A", (*s)->uuid.c_str(), (nx != seq3.end()) ? (*nx)->uuid.c_str() : ""));
			}
			check(n_object_snapshot::snapshot_to_text(objs3, rels3, fams3) == text, "world re-export equal");

			io.rm((char *)wpath);
			check(!io.is_exist((char *)wpath), "world cleanup");
		}
	}


	// ---- Round 046: multi-parent family + duplicate uuid policy
	{
		Object *pa = Object::create_by_name("Cobject");
		Object *pb = Object::create_by_name("Cobject");
		Object *a1 = Object::create_by_name("Cobject");
		Object *a2 = Object::create_by_name("Cobject");
		Object *b1 = Object::create_by_name("Cobject");
		Object *b2 = Object::create_by_name("Cobject");
		check(pa && pb && a1 && a2 && b1 && b2, "multi-parent fixtures");
		if (pa && pb && a1 && a2 && b1 && b2)
		{
			pa->uuid = "PA"; pb->uuid = "PB";
			a1->uuid = "A1"; a2->uuid = "A2"; b1->uuid = "B1"; b2->uuid = "B2";
			pa->addMe(a1); pa->addMe(a2);
			pb->addMe(b1); pb->addMe(b2);

			std::list<n_object_snapshot::FamRow> fams;
			fams.push_back(n_object_snapshot::FamRow("PA", "A1", "A2"));
			fams.push_back(n_object_snapshot::FamRow("PA", "A2", ""));
			fams.push_back(n_object_snapshot::FamRow("PB", "B1", "B2"));
			fams.push_back(n_object_snapshot::FamRow("PB", "B2", ""));

			std::list<n_object_snapshot::ObjRecord> objs;
			Object *all[6] = { pa, pb, a1, a2, b1, b2 };
			for (int i = 0; i < 6; ++i)
			{
				n_object_snapshot::ObjRecord rec;
				rec.uuid = all[i]->uuid; rec.name = all[i]->name; rec.class_name = "Cobject";
				rec.action = 0; rec.payload = all[i]->payload();
				objs.push_back(rec);
			}
			std::string text = n_object_snapshot::snapshot_to_text(objs, std::list<n_relation::RelationRow>(), fams);

			std::list<n_object_snapshot::ObjRecord> o2;
			std::list<n_relation::RelationRow> r2;
			std::list<n_object_snapshot::FamRow> f2;
			check(n_object_snapshot::snapshot_from_text(text, o2, r2, f2) && f2.size() == 4, "multi-parent parse");

			std::map<std::string, Object *> by;
			for (std::list<n_object_snapshot::ObjRecord>::iterator it = o2.begin(); it != o2.end(); ++it)
				if (by.count(it->uuid) == 0) by[it->uuid] = Object::load_row(it->class_name.c_str(), it->name.c_str(), it->uuid.c_str(), it->action, it->payload.c_str());
			check(by.size() == 6, "multi-parent rebuild objects");

			int rebuilt = 0;
			std::set<std::string> parents;
			for (std::list<n_object_snapshot::FamRow>::iterator it = f2.begin(); it != f2.end(); ++it) parents.insert(it->parent);
			for (std::set<std::string>::iterator p = parents.begin(); p != parents.end(); ++p)
			{
				std::list<n_object_family::FamilyRow> chain;
				std::set<std::string> nexts;
				for (std::list<n_object_snapshot::FamRow>::iterator it = f2.begin(); it != f2.end(); ++it)
				{
					if (it->parent != *p) continue;
					chain.push_back(n_object_family::FamilyRow(it->uuid.c_str(), it->nextsibling.c_str()));
					if (!it->nextsibling.empty()) nexts.insert(it->nextsibling);
				}
				std::string head;
				for (std::list<n_object_family::FamilyRow>::iterator it = chain.begin(); it != chain.end(); ++it)
					if (nexts.count(it->uuid) == 0) { head = it->uuid; break; }
				std::list<std::string> ord;
				n_object_family::order_children(head.c_str(), chain, ord);
				rebuilt += by[*p]->load_family(ord, by);
			}
			check(rebuilt == 4, "multi-parent families rebuilt");
			check(by["PA"]->family.size() == 2 && by["PB"]->family.size() == 2, "multi-parent sizes");
			Object *paFirst = (Object *)by["PA"]->family.front();
			Object *pbFirst = (Object *)by["PB"]->family.front();
			check(paFirst->uuid == "A1" && pbFirst->uuid == "B1", "multi-parent order");

			// duplicate uuid: first wins, duplicates counted
			std::string dupText;
			dupText += "O|D-1|First|Cobject|0|{\"coord\":{\"x\":0,\"y\":0,\"z\":0},\"time\":{\"start\":0,\"at\":0,\"end\":0},\"action\":0}\n";
			dupText += "O|D-1|Second|Cobject|0|{\"coord\":{\"x\":9,\"y\":0,\"z\":0},\"time\":{\"start\":0,\"at\":0,\"end\":0},\"action\":0}\n";
			std::list<n_object_snapshot::ObjRecord> dObjs;
			std::list<n_relation::RelationRow> dRels;
			std::list<n_object_snapshot::FamRow> dFams;
			check(n_object_snapshot::snapshot_from_text(dupText, dObjs, dRels, dFams), "duplicate parse");
			check(n_object_snapshot::duplicate_uuid_count(dObjs) == 1, "duplicate counted");
			std::map<std::string, Object *> dby;
			for (std::list<n_object_snapshot::ObjRecord>::iterator it = dObjs.begin(); it != dObjs.end(); ++it)
				if (dby.count(it->uuid) == 0) dby[it->uuid] = Object::load_row(it->class_name.c_str(), it->name.c_str(), it->uuid.c_str(), it->action, it->payload.c_str());
			check(dby.size() == 1 && dby["D-1"]->name == "First", "duplicate first wins");
			check(dby["D-1"]->coord.x == 0, "duplicate first payload");
		}
	}


	// ---- Round 047: duplicate edge policy
	{
		std::list<n_relation::RelationRow> rels;
		rels.push_back(n_relation::RelationRow("S", "code", "T"));
		rels.push_back(n_relation::RelationRow("S", "code", "T"));
		rels.push_back(n_relation::RelationRow("S", "human", "T"));
		check(n_object_snapshot::duplicate_relation_count(rels) == 1, "relation duplicate counted");
		check(rels.size() == 3, "relation duplicates kept (multi-edge)");

		std::list<n_object_snapshot::FamRow> fams;
		fams.push_back(n_object_snapshot::FamRow("P", "C1", "C2"));
		fams.push_back(n_object_snapshot::FamRow("P", "C1", "C2"));
		fams.push_back(n_object_snapshot::FamRow("P", "C2", ""));
		check(n_object_snapshot::duplicate_family_edge_count(fams) == 1, "family duplicate counted");
		check(n_object_snapshot::dedupe_family_rows(fams) == 1, "family dedupe removed 1");
		check(fams.size() == 2, "family dedupe size");

		Object *p = Object::create_by_name("Cobject");
		Object *c1 = Object::create_by_name("Cobject");
		Object *c2 = Object::create_by_name("Cobject");
		p->uuid = "P"; c1->uuid = "C1"; c2->uuid = "C2";
		std::list<n_object_family::FamilyRow> chain;
		for (std::list<n_object_snapshot::FamRow>::iterator it = fams.begin(); it != fams.end(); ++it)
			chain.push_back(n_object_family::FamilyRow(it->uuid.c_str(), it->nextsibling.c_str()));
		std::list<std::string> ord;
		n_object_family::order_children("C1", chain, ord);
		std::map<std::string, Object *> by;
		by["C1"] = c1; by["C2"] = c2;
		check(p->load_family(ord, by) == 2, "family rebuilt after dedupe");
		check(p->family.size() == 2, "no double attach");
	}


	// ---- Round 048: world SQL dump (objects + relations)
	{
		Object *sa = Object::create_by_name("Cobject");
		Object *sb = Object::create_by_name("Cobject");
		check(sa && sb, "sql fixtures");
		if (sa && sb)
		{
			sa->uuid = "S-A"; sb->uuid = "S-B";
			sa->name = "SqlA"; sb->name = "SqlB";
			sa->action = 3;
			Orelation sr; sr.set(sb, RelationType::code); sa->add_relation(sb, &sr);

			std::list<std::string> stmts;
			stmts.push_back(n_object_export::export_object_sql(sa, "Cobject"));
			stmts.push_back(n_object_export::export_object_sql(sb, "Cobject"));
			stmts.push_back(n_relation::relation_insert_sql(sa->uuid.c_str(), sa->name.c_str(),
				sb->uuid.c_str(), sb->name.c_str(), n_relation::relation_type_name(RelationType::code)));

			std::string dump;
			for (std::list<std::string>::iterator it = stmts.begin(); it != stmts.end(); ++it) dump += *it + "\n";

			int inserts = 0;
			size_t pos = 0;
			while ((pos = dump.find("INSERT INTO organization", pos)) != std::string::npos) { inserts++; pos++; }
			check(inserts == 3, "sql dump has 3 inserts");
			check(dump.find("'S-A','SqlA','node','Cobject',3,") != std::string::npos, "sql object row A");
			check(dump.find("'S-A','SqlA','relation','S-B','code','SqlB'") != std::string::npos, "sql relation row");

			const char *spath = "E:\\github\\iwant\\ai\\object-factory\\tmp_world_048.sql";
			Cfile io;
			check(io.f_write((char *)spath, (void *)dump.c_str(), dump.size()) == dump.size(), "sql write");
			check(io.f_read((char *)spath) == 0 && std::string(io.addr, io.size) == dump, "sql text equal");

			bool all_end_semicolon = true;
			size_t start = 0;
			while (start < dump.size())
			{
				size_t e = dump.find('\n', start);
				std::string line = dump.substr(start, e == std::string::npos ? std::string::npos : e - start);
				if (!line.empty() && line[line.size() - 1] != ';') all_end_semicolon = false;
				if (e == std::string::npos) break;
				start = e + 1;
			}
			check(all_end_semicolon, "every statement ends with semicolon");

			io.rm((char *)spath);
			check(!io.is_exist((char *)spath), "sql cleanup");
		}
	}


	// ---- Round 049: SQL escape security
	{
		std::string s1 = n_object_row::object_insert_sql("U'1", "a\\'b", "C\\x", 1, nullptr);
		check(s1.find("a\\\\''b") != std::string::npos, "backslash+quote escaped");
		check(s1.find("C\\\\x") != std::string::npos, "class backslash escaped");

		std::string s2 = n_object_row::object_insert_sql("U2", "a\nb", "Cobject", 0, nullptr);
		check(s2.find("a\\nb") != std::string::npos, "newline escaped");
		check(s2.find('\n') == std::string::npos, "no raw newline in statement");

		std::string s3 = n_relation::relation_insert_sql("S\\", "n\\'x", "T", "d", "code");
		check(s3.find("n\\\\''x") != std::string::npos, "relation name escaped");
		check(s3.find("S\\\\") != std::string::npos, "relation uuid escaped");
	}


	// ---- Round 051: keywords value semantics (Cvalue, plain helper class)
	{
		Cvalue vi = Cvalue::make_int(41);
		check(vi.as_int() == 41 && std::string(vi.type_name()) == "int" && vi.to_string() == "41", "int value");

		Cvalue vr = Cvalue::make_real(1.5);
		check(vr.as_real() == 1.5 && std::string(vr.type_name()) == "real", "real value");

		Cvalue vs = Cvalue::make_string("abc");
		check(vs.size() == 3 && vs.as_string() == "abc" && vs.as_bool(), "string value");

		Cvalue ve = Cvalue::make_string("");
		check(ve.as_bool() == false, "empty string is false");

		Cvalue vb = Cvalue::make_bool(false);
		check(vb.as_int() == 0 && vb.to_string() == "false", "bool value");

		Cvalue vn = Cvalue::make_none();
		check(vn.is_none() && !vn.as_bool() && vn.to_string() == "none", "none value");

		Cvalue va = Cvalue::make_array();
		check(va.size() == 0 && !va.as_bool(), "array empty");
		va.items.push_back(Cvalue::make_int(1));
		va.items.push_back(Cvalue::make_string("x"));
		check(va.size() == 2 && va.as_bool(), "array items");

		check(Cvalue::make_string("42").as_int() == 42, "string to int");
		check(Cvalue::make_int(7).as_bool() && !Cvalue::make_int(0).as_bool(), "int truthiness");
	}


	// ---- Round 052: keywords execution environment (Ccontext)
	{
		Ckeyword_exec exec;
		Cvalue out;

		check(exec.set("x", Cvalue::make_int(7)) == 0, "context set");
		check(exec.get("x", out) == 0 && out.as_int() == 7, "context get");

		check(exec.push_scope() == 0, "push scope");
		check(exec.declare("y", Cvalue::make_int(3)) == 0, "declare in scope");
		check(exec.get("y", out) == 0 && out.as_int() == 3, "get scoped");

		exec.set("z", Cvalue::make_int(1));
		exec.push_scope();
		exec.declare("z", Cvalue::make_int(2));
		check(exec.get("z", out) == 0 && out.as_int() == 2, "inner shadow via declare");
		exec.pop_scope();
		check(exec.get("z", out) == 0 && out.as_int() == 1, "outer restored");

		// set() walks the scope chain: it writes through to an existing outer variable
		exec.push_scope();
		exec.set("z", Cvalue::make_int(5));
		check(exec.get("z", out) == 0 && out.as_int() == 5, "set writes through");
		exec.pop_scope();
		check(exec.get("z", out) == 0 && out.as_int() == 5, "outer changed by inner set");
		exec.pop_scope();

		exec.emit("hello");
		check(exec.output.find("hello") != std::string::npos, "emit appends output");
		check(!exec.stopped(), "not stopped initially");
	}


	// ---- Round 053: minimal AST evaluation (1+2)
	{
		Ckeyword_exec ev;
		Cvalue r;

		check(ev.eval(mk_bin("+", mk_num("1"), mk_num("2")), r) == 0 && r.as_int() == 3, "1+2=3");
		check(ev.eval(mk_bin("*", mk_num("6"), mk_num("7")), r) == 0 && r.as_int() == 42, "6*7=42");
		check(ev.eval(mk_bin("/", mk_num("7"), mk_num("2")), r) == 0 && r.as_int() == 3, "7/2=3 (int)");
		check(ev.eval(mk_bin("%", mk_num("10"), mk_num("3")), r) == 0 && r.as_int() == 1, "10%3=1");
		check(ev.eval(mk_bin("+", mk_num("1"), mk_num("2.5")), r) == 0 && r.as_real() == 3.5, "1+2.5=3.5");
		check(ev.eval(mk_bin("<", mk_num("1"), mk_num("2")), r) == 0 && r.as_bool(), "1<2 true");

		Ckeyword_node *sa = new Ckeyword_node(); sa->kind = "String"; sa->value = "\"a\"";
		Ckeyword_node *sb = new Ckeyword_node(); sb->kind = "String"; sb->value = "\"b\"";
		check(ev.eval(mk_bin("+", sa, sb), r) == 0 && r.as_string() == "ab", "\"a\"+\"b\"=ab");

		ev.reset_control();
		int zrc = ev.eval(mk_bin("/", mk_num("1"), mk_num("0")), r);
		check(zrc != 0, "division by zero rejected");
	}

	printf("checks=%d fail=%d\n", g_checks, g_fail);
	return (g_fail == 0) ? 0 : 1;
}
