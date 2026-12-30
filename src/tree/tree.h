#ifndef TREE_H
#define TREE_H

#include "object/object.h"
#include "tree_node.h"
#include "tree_func.h"
#include "tree_action.h"

#include <set>
#include <string>
#include <unordered_set>
#include <vector>

namespace n_tree {

	typedef std::list<tree_node *> tree_list;

	// Generic ordered tree/forest container.
	//
	// Legacy contract: list/add/operator+=/traversal keep caller ownership (a
	// stack node attached with += is never deleted by Ctree). New helper
	// methods new_node/new_root/new_child allocate nodes tracked in owned_nodes;
	// only those nodes are deleted by remove/destroy/clear/~Ctree.
	//
	// Copy/assignment deep-clone the reachable forest into owned nodes. Each
	// source node is cloned once on first preorder occurrence: cycles and shared
	// DAG nodes are skipped afterwards (matching traversal/size cycle safety),
	// duplicate list roots clone once, and payloads/metadata/data are copied.
	// Copy is copy-and-swap with cleanup on constructor failure; CLI fields are
	// not copied. remove_node removes owned nodes wherever they are attached
	// (including an external mixed-ownership parent) or external nodes reachable
	// from this forest; it never detaches a node owned/reachable only by another
	// Ctree. clear() detaches external children/parents before deleting owned
	// nodes, so mixed ownership across Ctrees is safe on destruction.
	class Ctree :public Object
	{
	public:
		tree_list list;//tree[n] list
		std::set<tree_node *> owned_nodes;//nodes allocated by new_*/clone, freed by Ctree
	public:
		Ctree();
		~Ctree();
		Ctree(const Ctree &other);
		Ctree &operator = (const Ctree &other);
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree); }

		// Legacy non-owning traversal/add API.
		int traversal(Ctree *tree, Ctree_func *tree_func = nullptr);
		void add(tree_node *tree);

		// Ownership-aware construction helpers.
		tree_node *new_node(long long value = 0, const std::string &label = "");
		tree_node *new_root(long long value = 0, const std::string &label = "");
		tree_node *new_child(tree_node *parent, long long value = 0, const std::string &label = "");
		// Payload-aware helpers (G2): create owned nodes carrying tree_payload
		// (Udata/void*/Object*/custom/scalar/string/bytes); clone/copy deep-copies
		// the payload. Legacy value/label helpers above are unchanged.
		tree_node *new_node(const tree_payload &payload, const std::string &label = "");
		tree_node *new_node(tree_payload &&payload, const std::string &label = "");
		tree_node *new_root(const tree_payload &payload, const std::string &label = "");
		tree_node *new_root(tree_payload &&payload, const std::string &label = "");
		tree_node *new_child(tree_node *parent, const tree_payload &payload, const std::string &label = "");
		tree_node *new_child(tree_node *parent, tree_payload &&payload, const std::string &label = "");
		void add_root(tree_node *root);
		// Detach and optionally delete the node/subtree when it is owned by this
		// Ctree. External nodes are only detached, never deleted.
		bool remove_root(tree_node *root, bool destroy = true);
		bool remove_node(tree_node *node, bool destroy = true);
		void clear();

		bool empty() const;
		size_t size() const;
		size_t root_count() const;
		tree_node *root(size_t index = 0) const;
		int height() const;
		bool contains(const tree_node *node) const;

		// Iterative traversal helpers across the whole forest.
		std::vector<tree_node *> preorder() const;
		std::vector<tree_node *> postorder() const;
		std::vector<tree_node *> level_order() const;

		// Command surface (tree_action.i): six-step deal_cmd + BITn action table.
		int set_action_parameter(int argc, char *argv[]);
		int do_action(void *a = nullptr) override;
		int deal_cmd(int argc, char *argv[]) override;
		std::vector<std::string> cli_args;
		std::string cli_file;
		bool cli_recursive;

	private:
		tree_node *clone_subtree(const tree_node *src, std::unordered_set<const tree_node *> &seen);
		void destroy_owned_subtree(tree_node *node);
		void swap_state(Ctree &other) noexcept;

	public://operator function
		void operator += (tree_node *tree) { this->add(tree); }
	};
}

using namespace n_tree;

// Umbrella: including tree/tree.h exposes the generic tree algorithms and
// the specialized data structures of the tree package.
#include "tree_algo.h"
#include "tree_generic.h"
#include "tree_map.h"
#include "tree_bst.h"
#include "tree_rb.h"
#include "tree_btree.h"
#include "tree_bplus.h"
#include "tree_treap.h"
#include "tree_splay.h"
#include "tree_lca.h"
#include "tree_hld.h"
#include "tree_lct.h"
#include "tree_codec.h"
#include "tree_db.h"
#include "tree_rmq.h"
#include "tree_iso.h"
#include "tree_centroid.h"
#include "tree_leftist.h"
#include "tree_skew.h"
#include "tree_avl.h"
#include "tree_heap.h"
#include "tree_trie.h"
#include "tree_segment.h"
#include "tree_fenwick.h"
#include "tree_union_find.h"

#endif
