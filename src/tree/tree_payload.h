#ifndef TREE_PAYLOAD_H
#define TREE_PAYLOAD_H

#include "object/object.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace n_tree_payload {

	// Generic node payload for the tree package (round G1).
	//
	// A tree_payload is a self-contained, value-semantic tagged value that can
	// carry arbitrary data on a tree node:
	//   - native scalars: bool / int64 / uint64 / double;
	//   - owned std::string / std::wstring / arbitrary bytes;
	//   - a borrowed void* (identity) or Object* (identity, borrowed);
	//   - a custom user type: data pointer + size + tree_payload_ops callbacks
	//     (compare/equal/hash/text/clone/destroy), borrowed or owned;
	//   - a Udata/u_data bridge: scalar, string, wstring, buffer and pointer
	//     kinds, preserving the original UdataType and len. Strings, wstrings and
	//     buffers are deep-copied into owned storage so the payload does not
	//     dangle; pointer kinds stay borrowed.
	//
	// Value semantics: copying deep-copies strings/bytes and custom payloads
	// (through ops->clone); owned custom payloads must therefore supply both
	// clone and destroy. Move/swap are supported; assignment is copy-and-swap.
	//
	// Canonical total order (`compare`) is used by generic searches, predicates
	// and the payload-keyed ordered map. Rules:
	//   none < numeric family < string family < wstring family < bytes family
	//   < pointer family < object family < Udata typed-pointer family < custom.
	//   * Numeric family = native bool/int/uint/real + Udata bool/integer/real
	//     scalars; compared by mathematical value across types (e.g. int 5,
	//     uint 5 and real 5.0 compare equal). -0.0 == +0.0; NaN compares equal to
	//     NaN and sorts before every number (a stable total order for maps).
	//   * string family = native string + Udata std::string*; null Udata string
	//     sorts before any non-null string (null != empty).
	//   * wstring / bytes families follow the same null-first rule (bytes mixes
	//     native bytes and Udata buffer).
	//   * pointer family = native pointer + Udata void*: address order.
	//   * object family = native Object*: address order.
	//   * Udata typed pointer arrays (char*, int*, double*, ...): same UdataType
	//     required; null first; then element-wise up to min(len), then len.
	//   * custom: tag order, then ops->compare (fallback pointer order).
	// `equal(a, b)` is exactly `compare(a, b) == 0`; `hash()` is consistent with
	// equality for all built-in kinds (equal values hash equally across
	// int/uint/real/Udata numeric representations and across native/Udata string,
	// wstring and bytes representations). Custom ops must provide hash consistent
	// with equal/compare if hashing is used; without ops->hash the pointer bits
	// are hashed (consistent only with pointer-identity equality).
	//
	// Serialization tags (used by tree-codec/2 and tree-db/2 in round G6):
	//   "none", "bool", "i64", "u64", "f64", "string", "wstring", "bytes",
	//   "ptr", "object", "custom.<tag>", "udata.<type>".
	//   wstring/pointer/object/typed-pointer payloads are runtime-only and are
	//   rejected by the serializer with an explicit error.

	enum class TreePayloadKind
	{
		none = 0,
		boolean,
		integer,
		unsigned_integer,
		real,
		string,
		wstring,
		bytes,
		pointer,
		object,
		custom,
		udata
	};

	// Lifecycle / comparison callbacks for custom payloads (tree_payload_ops).
	//
	// Contract:
	//   - `tag` is a stable, non-empty ASCII token of [A-Za-z0-9_.-] (max 64
	//     chars, no ':') unique per concrete C++ type. It is stored for the
	//     lifetime of the payload, so use a string literal or static buffer.
	//   - `data`/`size` are exactly what was passed to make_custom(); borrowed
	//     payloads keep the caller's lifetime, owned payloads must be created
	//     with clone + destroy.
	//   - compare/equal/hash are optional; when absent, pointer identity is used
	//     for compare/equal and pointer bits for hash. If compare/equal are
	//     content-based, provide a consistent hash so ordered/hash structures
	//     stay coherent.
	//   - to_text/from_text are optional; both are required to serialize/decode a
	//     custom payload in tree-codec/2 or tree-db/2. from_text must allocate
	//     memory freeable by destroy() and report its byte size in out_size.
	//   - clone returns a new independent pointer (freed by destroy); may return
	//     nullptr to report failure (a copy then becomes empty) or when the type
	//     is intentionally non-copyable (do not mark such payloads owned).
	struct tree_payload_ops
	{
		const char *tag;
		int (*compare)(const void *a, size_t a_size, const void *b, size_t b_size);
		bool (*equal)(const void *a, size_t a_size, const void *b, size_t b_size);
		unsigned long long (*hash)(const void *a, size_t a_size);
		bool (*to_text)(const void *a, size_t a_size, std::string &out);
		bool (*from_text)(const std::string &text, void **out, size_t &out_size);
		void *(*clone)(const void *a, size_t a_size);
		void (*destroy)(void *a, size_t a_size);
	};

	// Stable UdataType spelling used by `udata.<type>` payload tags.
	const char *udata_type_name(UdataType type);
	bool udata_type_from_name(const char *name, UdataType &out);
	bool udata_type_valid(UdataType type);

	// Udata 32-type conformance helpers (G12): enum order is stable and
	// udata_type_count() == 32 (none + 31 payload types). is_numeric covers
	// bool/integer/real scalars (14); is_typed_pointer covers the 13 typed
	// pointer-array types; is_codec_serializable is true for the 14 numeric
	// types plus string and buffer (16).
	size_t udata_type_count();
	UdataType udata_type_at(size_t index);//none for an out-of-range index
	bool udata_type_is_numeric(UdataType type);
	bool udata_type_is_typed_pointer(UdataType type);
	bool udata_type_is_codec_serializable(UdataType type);

	// Simple tag -> ops resolver for custom payloads (codec/DB decode). It does
	// not own or copy the ops tables; they must outlive the registry.
	class tree_payload_registry
	{
	public:
		tree_payload_registry() {}
		bool add(const tree_payload_ops *ops);
		const tree_payload_ops *find(const char *tag) const;
		size_t size() const { return this->entries.size(); }
		void clear() { this->entries.clear(); }
	private:
		std::vector<const tree_payload_ops *> entries;
	};

	class tree_payload
	{
	public:
		tree_payload();
		tree_payload(const tree_payload &other);
		tree_payload(tree_payload &&other) noexcept;
		~tree_payload();
		tree_payload &operator = (const tree_payload &other);
		tree_payload &operator = (tree_payload &&other) noexcept;
		void swap(tree_payload &other) noexcept;
		void clear();

		// ---- factories ----
		static tree_payload make_none();
		static tree_payload make_bool(bool value);
		static tree_payload make_int(long long value);
		static tree_payload make_uint(unsigned long long value);
		static tree_payload make_real(double value);
		static tree_payload make_string(const std::string &value);
		static tree_payload make_string(const char *value);//nullptr -> empty string
		static tree_payload make_wstring(const std::wstring &value);
		static tree_payload make_bytes(const void *data, size_t size);//data may be null only when size==0
		static tree_payload make_bytes(const std::string &value);
		static tree_payload make_pointer(void *pointer);//borrowed identity
		static tree_payload make_object(Object *object);//borrowed identity
		// G12 Object* ownership: owned objects are shared-owned through a
		// control block created by make_owned_object/make_object(obj,true):
		// copies share the same Object identity (no deep clone), the last
		// payload copy deletes it via the virtual destructor, and borrowed
		// payloads never delete. A null object never becomes owned. Owned object
		// payloads are runtime-only (codec/DB v2 reject them); format() shows
		// object(owned,0x...) for owned and object(0x...) for borrowed.
		static tree_payload make_owned_object(Object *object);
		static tree_payload make_object(Object *object, bool owned);
		// ops is required; owned requires ops->clone and ops->destroy. On invalid
		// arguments returns none and sets *ok=false (if ok is non-null).
		static tree_payload make_custom(void *data, size_t size,
			const tree_payload_ops *ops, bool owned = false, bool *ok = nullptr);
		static tree_payload make_udata(const Udata &value);

		// ---- state ----
		TreePayloadKind kind() const { return this->kind_value; }
		bool is_none() const { return this->kind_value == TreePayloadKind::none; }
		bool is_numeric() const;
		bool is_udata() const { return this->kind_value == TreePayloadKind::udata; }
		bool is_owned() const { return this->owned_value; }
		const tree_payload_ops *ops() const { return this->ops_value; }
		UdataType udata_type() const { return this->udata_value.type; }
		size_t udata_len() const { return this->udata_value.len; }
		// For udata payloads returns a view whose string/wstring/buffer pointers
		// reference this payload's owned copies (valid while *this is alive and
		// unmodified); returns nullptr for other kinds.
		const Udata *udata_view() const;
		// Deep copy of the Udata view (or a converted Udata for native kinds) is
		// NOT performed: the returned Udata borrows this payload where applicable.
		bool get_udata(Udata &out) const;

		// Convenience views: return nullptr / 0 / empty when the kind differs.
		void *pointer() const;
		// Borrowed address view of the represented data: pointer/object/custom
		// payloads return their stored pointer; native string/bytes/wstring return
		// the character storage; Udata pointer/string/wstring/buffer values return
		// the current view pointer; numeric/none return nullptr. Valid only while
		// *this is alive and unmodified.
		void *address() const;
		Object *object() const;
		const void *custom_data() const;
		size_t custom_size() const;
		const std::string &string_value() const;
		const std::wstring &wstring_value() const;
		const std::string &bytes_value() const;
		bool bool_value() const;
		long long int_value() const;
		unsigned long long uint_value() const;
		double real_value() const;

		// Lossless conversions; false when the payload is not numeric or does not
		// fit the target without losing value (fractional/non-finite real to
		// integer, negative to unsigned, uint > LLONG_MAX to int, NaN to integer
		// or real).
		bool to_int(long long &out) const;
		bool to_uint(unsigned long long &out) const;
		bool to_real(double &out) const;
		// Lenient accessors used by weight projections: real values are truncated
		// toward zero when finite/in range; other non-representable values yield 0.
		long long as_int() const;
		unsigned long long as_uint() const;
		double as_real() const;

		// ---- ordering / equality / hashing / text ----
		int compare(const tree_payload &other) const;
		bool equal(const tree_payload &other) const { return this->compare(other) == 0; }
		unsigned long long hash() const;
		std::string type_tag() const;
		std::string format() const;

		// FNV-1a 64-bit and a deterministic combine helper (used by generic
		// structural hashing and maps).
		static unsigned long long hash_bytes(const void *data, size_t size);
		static unsigned long long hash_combine(unsigned long long seed, unsigned long long value);

	private:
		TreePayloadKind kind_value;
		Udata udata_value;//canonical for kind==udata
		long long int_value_data;
		unsigned long long uint_value_data;
		double real_value_data;
		bool bool_value_data;
		bool udata_null_value;//Udata string/wstring/buffer pointer was null
		std::string string_value_data;//string / bytes / Udata string / Udata buffer
		std::wstring wstring_value_data;//wstring / Udata wstring
		void *pointer_value;
		std::shared_ptr<Object> object_owner;//G12 shared ownership for owned object payloads
		size_t size_value;
		const tree_payload_ops *ops_value;
		bool owned_value;

		void reset();
		void fix_udata_view();
		void copy_from_impl(const tree_payload &other);
		void swap_impl(tree_payload &other) noexcept;
		std::string format_udata_content() const;
	};

	// Serialization codec for one payload (G6): tag + whitespace-free text token.
	//
	// Supported encodings (tag -> text):
	//   none -> "-"; bool -> "0"/"1"; i64 -> signed decimal; u64 -> unsigned decimal;
	//   f64 -> 16 lowercase hex digits of the IEEE-754 binary64 bit pattern;
	//   string/bytes -> "-" for empty, otherwise even-length hex bytes;
	//   custom.<tag> -> "-" for empty text, otherwise hex of ops->to_text bytes;
	//   udata.<type> -> "<len>:<data>" where data is: signed/unsigned decimal for
	//     integer/bool/wchar scalars, 8 (float) or 16 (double) hex digits for
	//     IEEE-754 bits, "-" for null / "." for empty / hex for non-empty
	//     std_string_ss and buffer contents. len is preserved exactly.
	// Runtime-only payloads are rejected with an explicit error: wstring, pointer,
	// object, Udata wstring and all Udata pointer/array types.
	// Limits: tag <= 128 bytes (without "custom."/"udata." prefix); text token
	// <= max_text bytes (1 MiB); udata len <= max_udata_len (1,000,000).
	// decode() resolves custom.<tag> through registry (required for custom) and
	// requires ops->from_text, ops->clone and ops->destroy on the resolved ops.
	// Empty input/output strings are cleared on failure and *err receives a short
	// reason when non-null.
	class tree_payload_codec
	{
	public:
		static const size_t max_text = 1048576;
		static const size_t max_tag = 128;
		static const size_t max_udata_len = 1000000;
		static bool encode(const tree_payload &value, std::string &tag,
			std::string &text, std::string *err = nullptr);
		static bool decode(const std::string &tag, const std::string &text,
			tree_payload &out, const tree_payload_registry *registry = nullptr,
			std::string *err = nullptr);
	};

	bool operator == (const tree_payload &a, const tree_payload &b);
	bool operator != (const tree_payload &a, const tree_payload &b);
	bool operator < (const tree_payload &a, const tree_payload &b);
	bool operator <= (const tree_payload &a, const tree_payload &b);
	bool operator > (const tree_payload &a, const tree_payload &b);
	bool operator >= (const tree_payload &a, const tree_payload &b);
}

using namespace n_tree_payload;

#endif
