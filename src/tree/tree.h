#ifndef TREE_H
#define TREE_H

#include "object/object.h"
#include "tree_node.h"
#include "tree_func.h"
#include "tree_spec.h"

#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace n_tree {

	typedef std::list<tree_node *> tree_list;

	//Generic tree/forest. A Ctree may contain several roots (forest); most
	//builders create one root whose kind identifies the tree category
	//(FileTree/SourceTree/CodeTree/PowerTree/KnowledgeTree/ObjectTree/...).
	//Nodes created through create_root/create_node are owned by this tree;
	//legacy add()/operator+= keep caller ownership for stack nodes.
	class Ctree :public Object
	{
	public:
		tree_list list;//tree roots; legacy public API
		std::string kind;//FileTree/SourceTree/CodeTree/PowerTree/...
		std::string language;//source/code tree language
		std::string source_path;//origin path for file/code trees
		std::string source_text;//optional source retained by code-tree builder
		std::map<std::string, std::string> attrs;//tree-level metadata
		std::vector<CtreeToken> tokens;//ordered token stream for code trees (interpreter sidecar)
		std::vector<CtreeDiagnostic> diagnostics;//lex/parse/build diagnostics
		std::set<tree_node *> owned_nodes;//nodes allocated/owned by this Ctree
	public:
		Ctree();
		Ctree(const std::string &kind, const std::string &name = "");
		Ctree(const Ctree &other);
		Ctree &operator=(const Ctree &other);
		~Ctree();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree); }

		//---- lifetime / construction ----
		void clear();
		tree_node *create_root(const std::string &kind = "Root", const std::string &name = "",
			const std::string &value = "");
		tree_node *create_node(tree_node *parent, const std::string &kind, const std::string &name = "",
			const std::string &value = "");
		tree_node *adopt(tree_node *node, tree_node *parent = nullptr);//take ownership of an existing node
		void add(tree_node *tree);//legacy: append root, caller keeps ownership
		void add_root(tree_node *tree) { this->add(tree); }
		tree_node *root(size_t index = 0) const;
		const tree_list &roots() const { return this->list; }
		bool empty() const { return this->list.empty(); }
		size_t root_count() const { return this->list.size(); }
		int remove_node(tree_node *node, bool destroy = false);
		int remove_root(size_t index = 0, bool destroy = false);
		void unlink_root(tree_node *node);//detach from root list but keep ownership

		//---- traversal / query ----
		int traversal(Ctree *tree, Ctree_func *tree_func = nullptr);//legacy entry; returns visited nodes
		int walk(Ctree_func *tree_func, int order = 0);//0 pre-order, 1 post-order, 2 breadth-first
		std::vector<tree_node *> preorder() const;
		std::vector<tree_node *> postorder() const;
		std::vector<tree_node *> breadth_first() const;
		size_t node_count() const;
		size_t leaf_count() const;
		int height() const;
		tree_node *find(const std::string &kind, const std::string &name = "") const;
		tree_node *find_by_id(int id) const;
		tree_node *find_by_uuid(const std::string &uuid) const;
		std::vector<tree_node *> find_all(const std::string &kind, const std::string &name = "") const;
		std::vector<tree_node *> find_contains(const std::string &kind, const std::string &text) const;
		std::vector<tree_node *> find_attr(const std::string &key, const std::string &value = "") const;
		tree_node *node_at_path(const std::string &path) const;
		std::string path_of(const tree_node *node, char separator = '/') const;
		int sort_children(bool recursive = true);
		std::string source_slice(const tree_node *node) const;
		std::string token_text(size_t begin, size_t end) const;//inclusive token range; empty on bad range
		int validate(std::string *err = nullptr) const;//parent/child symmetry, roots, cycle check

		//---- 4D / time snapshots ----
		int snapshot_at(long long time_point, Ctree &out) const;

		//---- copy / merge ----
		int clone(Ctree &out) const;
		tree_node *clone_node(const tree_node *node);
		int merge(const Ctree &other, bool under_root = true);

		//---- serialization ----
		std::string to_json(bool pretty = false, bool include_source = false, bool include_tokens = false) const;
		int from_json(const std::string &json, std::string *err = nullptr);
		int save_json(const std::string &path, bool pretty = true) const;
		int load_json(const std::string &path, std::string *err = nullptr);
		std::string to_legacy_json() const;//flat code_tree/1 style, for Ccode_tree interop
		std::string to_text() const;
		std::string to_dot() const;
		void print(std::ostream &out = std::cout) const;

		//---- convenience builders (delegate to builder classes) ----
		int build_file_tree(const std::string &path, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_source_tree(const std::string &path, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_code_tree(const std::string &path, const std::string &lang = "",
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_code_text(const std::string &source, const std::string &lang,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_knowledge_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_from_outline(const std::string &text, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_from_paths(const std::vector<std::string> &paths, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_domain_tree(const std::string &domain, const CtreeSpec &spec,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_power_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_clock_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_reset_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_voltage_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_from_spec(const CtreeSpec &spec, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_object_tree(Object *object, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_timeline_tree(Object *timeline, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_world_tree(const std::vector<Ctree *> &snapshots, const std::vector<long long> &times,
			const CtreeBuildOptions &opt = CtreeBuildOptions());

	public://operator function
		void operator += (tree_node *tree) { this->add(tree); }
	};

}

using namespace n_tree;

//Umbrella include: tree.h exposes the generic tree plus all built-in builders.
#include "tree_code.h"
#include "tree_file.h"
#include "tree_knowledge.h"
#include "tree_domain.h"
#include "tree_object.h"
#include "tree_db.h"

#endif
