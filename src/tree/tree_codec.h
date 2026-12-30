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
	// bytes. Values are signed 64-bit decimals; type/property are signed ints;
	// decimal fields allow an optional '-' and leading zeros (CRLF accepted) but
	// reject '+', embedded whitespace, trailing junk and out-of-range values; the
	// encoder emits canonical lowercase hex / minimal decimal digits (O13/O16).
	// Encoding walks iteratively and rejects null roots/children, cycles, shared
	// nodes, labels > 1 MiB and > 1,000,000 nodes. Decoding is iterative, enforces
	// structural consistency/root counts/max_nodes and clears `out` on failure.
	// Ctree-level attrs and node_id are not serialized; node_id is reassigned.
	//
	// Format `tree-codec/2` (G6) extends v1 with generic node payloads:
	//   tree-codec/2
	//   roots <root_count>
	//   node <value> <type> <property> <child_count> <label_hex_or_-> <payload_tag> <payload_text>
	// Nodes are preorder; the payload columns use tree_payload_codec (built-in
	// scalars/string/bytes, Udata scalars/string/buffer, custom.<tag> with ops
	// to_text/from_text and a registry resolver; runtime-only pointer/object/
	// wstring payloads are rejected). v1 encode/decode stay byte-identical and
	// v1-only. encode_v2 always writes v2; decode_v2 accepts v2 only;
	// decode_auto detects the header and routes to v1 or v2 (v1 ignores the
	// registry). All structural rules/limits match v1; decode_v2 clears `out`
	// on failure and records a short reason.
	class Ctree_codec :public Object
	{
	public:
		Ctree_codec();
		~Ctree_codec();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_codec); }

		// Format identifier ("tree-codec/1").
		static const char *format();
		// Format identifier ("tree-codec/2").
		static const char *format_v2();
		// Encode one root subtree (roots=1). out is cleared first; false on
		// null root / cycle / shared node / null child / size-limit overflow.
		static bool encode(const tree_node *root, std::string &out);
		// Encode all roots of a Ctree forest (roots may be 0 for an empty Ctree).
		static bool encode(const n_tree::Ctree &tree, std::string &out);
		// Decode into out: out is cleared first; decoded nodes are owned by out.
		// On failure out is cleared, false is returned and *err (if non-null)
		// receives a short reason. max_nodes caps the number of node lines and is
		// itself clamped to the hard 1,000,000-node limit (callers can lower it,
		// not raise it).
		static bool decode(const std::string &text, n_tree::Ctree &out,
			std::string *err = nullptr, size_t max_nodes = 1000000);
		// v2 payload-aware encode (one root / forest); false clears out.
		static bool encode_v2(const tree_node *root, std::string &out);
		static bool encode_v2(const n_tree::Ctree &tree, std::string &out);
		// v2 decode (strict, payload-aware). Custom payloads are resolved through
		// `registry` (required when a custom payload is present); max_nodes is
		// clamped to the same hard 1,000,000-node limit.
		static bool decode_v2(const std::string &text, n_tree::Ctree &out,
			std::string *err = nullptr, size_t max_nodes = 1000000,
			const tree_payload_registry *registry = nullptr);
		// Header-detecting decode: "tree-codec/1" -> decode(), "tree-codec/2" ->
		// decode_v2(); other headers fail with "bad header". out is cleared first;
		// failure leaves out empty.
		static bool decode_auto(const std::string &text, n_tree::Ctree &out,
			std::string *err = nullptr, size_t max_nodes = 1000000,
			const tree_payload_registry *registry = nullptr);
	};
}

using namespace n_tree_codec;

#endif
