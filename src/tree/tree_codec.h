#ifndef TREE_CODEC_H
#define TREE_CODEC_H

#include "object/object.h"
#include "tree_node.h"

#include <cstddef>
#include <string>

namespace n_tree { class Ctree; }

namespace n_tree_codec {

	// Text serialization for general tree_node trees / Ctree forests.
	//
	// Format `tree-codec/1` (one logical item per line, blank lines ignored):
	//   tree-codec/1
	//   roots <root_count>
	//   node <value> <type> <property> <child_count> <label_hex_or_->
	// Nodes are listed in preorder across all roots; child_count is the number
	// of direct children. label is encoded as lowercase hex bytes ("-" for the
	// empty label), so labels may contain spaces, newlines, NUL and arbitrary
	// bytes. Values are signed 64-bit decimals; type/property are signed ints.
	// Encoding walks iteratively and rejects null roots/children, cycles, shared
	// nodes, labels > 1 MiB and > 1,000,000 nodes. Decoding is iterative, enforces
	// structural consistency/root counts/max_nodes and clears `out` on failure.
	// Ctree-level attrs and node_id are not serialized; node_id is reassigned.
	class Ctree_codec :public Object
	{
	public:
		Ctree_codec();
		~Ctree_codec();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_codec); }

		// Format identifier ("tree-codec/1").
		static const char *format();
		// Encode one root subtree (roots=1). out is cleared first; false on
		// null root / cycle / shared node / null child / size-limit overflow.
		static bool encode(const tree_node *root, std::string &out);
		// Encode all roots of a Ctree forest (roots may be 0 for an empty Ctree).
		static bool encode(const n_tree::Ctree &tree, std::string &out);
		// Decode into out: out is cleared first; decoded nodes are owned by out.
		// On failure out is cleared, false is returned and *err (if non-null)
		// receives a short reason. max_nodes caps the number of node lines.
		static bool decode(const std::string &text, n_tree::Ctree &out,
			std::string *err = nullptr, size_t max_nodes = 1000000);
	};
}

using namespace n_tree_codec;

#endif
