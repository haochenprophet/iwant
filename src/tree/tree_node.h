#ifndef TREE_NODE_H
#define TREE_NODE_H

#include "object/object.h"
#include "tree_func.h"

#include <list>
#include <map>
#include <string>
#include <vector>

namespace n_tree_node {

	typedef std::list<void *> tree_sub_node; //void* point to tree_node class
	typedef Udata tree_data;

	//Universal tree node: a labelled, ordered, attributed node with optional
	//object/time/space payload. parent/sub_node form the tree; all other fields
	//are additive metadata so old code using node_id/type/property/data still works.
	class tree_node
	{
	public:
		int node_id;
		int type; //legacy integer node type
		int property; //legacy property mask
		tree_data data;
		tree_sub_node sub_node;

		std::string kind; //File/Directory/Class/Function/Object/PowerDomain/...
		std::string name; //short label
		std::string value; //signature / initializer / raw value
		std::string type_name; //declared type / keyword / domain type
		std::string uuid; //stable tree-node identity (optional)
		std::string role; //edge role from parent: condition/body/param/member/arg/value/...
		std::map<std::string, std::string> attrs;
		int token_begin; //inclusive token index range in Ctree::tokens; -1 when unknown
		int token_end; //inclusive token index; -1 when unknown

		tree_node *parent;
		int line;
		int col;
		int end_line;
		int end_col;
		size_t offset;
		size_t length;

		void *object; //non-owning Object* payload (optional)
		std::string object_uuid;
		double x; //4D spacetime: 3-space coordinate + time range
		double y;
		double z;
		long long start_time;
		long long at_time;
		long long end_time;
	public:
		tree_node();
		tree_node(const std::string &kind, const std::string &name = "", const std::string &value = "");
		~tree_node();

		size_t sub_node_count() const { return this->sub_node.size(); }
		bool empty() const { return this->sub_node.empty(); }
		bool is_leaf() const { return this->sub_node.empty(); }
		tree_node *child(size_t index) const;
		std::vector<tree_node *> children() const;
		void add_sub_node(tree_node *node);//rejects self/ancestor cycles
		bool can_add_child(const tree_node *node) const;
		void remove_child(tree_node *node);
		void remove_all_children();
		void detach();
		tree_node *root();
		const tree_node *root() const;
		bool is_ancestor_of(const tree_node *node) const;
		int depth() const;
		std::string path(char separator = '/') const;

		std::string get_attr(const std::string &key, const std::string &fallback = "") const;
		void set_attr(const std::string &key, const std::string &value);
		bool has_attr(const std::string &key) const;
		void remove_attr(const std::string &key);

		void set_time(long long start, long long at, long long end);
		void set_space(double x, double y, double z);
		void set_object(void *object, const std::string &object_uuid = "");

		tree_node *find(const std::string &kind, const std::string &name = "");
		void collect(std::vector<tree_node *> &out) const;
		int get_id(bool display = true);
		//Walks node's subtree (or 'this' when node is null), calling tree_func->runme
		//once per node in pre-order. Returns the visited node count.
		int traversal(tree_node *node, Ctree_func *tree_func = nullptr);
		int traversal(Ctree_func *tree_func = nullptr) { return this->traversal(this, tree_func); }

		std::string to_text(int indent = 0) const;
		void print(std::ostream &out, int indent = 0) const;

	public://operator function
		void operator += (tree_node *node) { this->add_sub_node(node); }
		void operator += (void *node) { this->add_sub_node((tree_node *)node); }
	};

	class Ctree_node :public Object
	{
	public:
		tree_node node;
	public:
		Ctree_node();
		~Ctree_node();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_node); }
	};
}

using namespace n_tree_node;

#endif
