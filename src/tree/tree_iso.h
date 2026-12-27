#ifndef TREE_ISO_H
#define TREE_ISO_H

#include "object/object.h"
#include "tree_node.h"

namespace n_tree_iso {

	// Exact rooted/unrooted tree isomorphism and 64-bit structural hashes.
	//
	// Isomorphism uses AHU-style canonical subtree ids over one shared intern map
	// (exact, no hash-collision risk); unrooted trees are rooted at their one or
	// two centers and compared as unordered center pairs.  Paths are walked
	// iteratively; cycles, shared nodes and null children are rejected.
	// Node metadata is matched according to three flags (default: all compared;
	// pass false,false,false for pure structural shape comparison):
	//   match_values        node->value
	//   match_labels        node->label (byte-exact)
	//   match_type_property node->type and node->property
	//
	// Hashes are 64-bit deterministic structural fingerprints (same tree shape +
	// selected metadata => same hash); collisions are possible in principle, so
	// use isomorphic() when exactness is required.  Null roots are rejected by
	// every function.  Functions are static and stateless.
	class Ctree_iso :public Object
	{
	public:
		Ctree_iso();
		~Ctree_iso();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_iso); }

		static bool rooted_isomorphic(const tree_node *a, const tree_node *b,
			bool match_values = true, bool match_labels = true,
			bool match_type_property = true);
		static bool isomorphic(const tree_node *a, const tree_node *b,
			bool match_values = true, bool match_labels = true,
			bool match_type_property = true);
		static bool rooted_hash(const tree_node *root, unsigned long long &out,
			bool match_values = true, bool match_labels = true,
			bool match_type_property = true);
		static bool hash(const tree_node *root, unsigned long long &out,
			bool match_values = true, bool match_labels = true,
			bool match_type_property = true);
	};
}

using namespace n_tree_iso;

#endif
