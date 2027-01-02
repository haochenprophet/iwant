#ifndef LIBC_REGISTRY_H
#define LIBC_REGISTRY_H

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

#include "libc_handles.h"

namespace n_libc {

	//Tagged value kinds.  The first six preserve the original libc sample
	//layout; bool and handle are additive so existing callers stay valid.
	enum LibcType
	{
		libc_void = 0,
		libc_int,
		libc_uint,
		libc_real,
		libc_string,
		libc_bytes,
		libc_bool,
		libc_handle
	};

	//Capability/risk flags used by the interpretation layer policy.  A
	//signature carries the union of what it may do; the default policy only
	//allows pure/memory/stdio/time read operations.
	enum LibcFlag : unsigned int
	{
		libc_flag_none = 0,
		libc_flag_pure = 1u << 0,//no side effects, deterministic
		libc_flag_memory = 1u << 1,//reads/writes bytes or memory handles
		libc_flag_stdio = 1u << 2,//FILE* handle operations
		libc_flag_fs_read = 1u << 3,//reads files or environment paths
		libc_flag_fs_write = 1u << 4,//creates/removes/renames files
		libc_flag_process = 1u << 5,//exit/abort/system/process control
		libc_flag_env = 1u << 6,//reads/writes environment
		libc_flag_time = 1u << 7,//clock/time reads
		libc_flag_locale = 1u << 8,//locale-sensitive behaviour
		libc_flag_stateful = 1u << 9,//hidden global/thread state
		libc_flag_unsafe = 1u << 10,//unsafe in the C sense (gets/tmpnam/%n)
		libc_flag_variadic = 1u << 11,//varargs-style signature
		libc_flag_out = 1u << 12,//writes out-parameters (result.outputs)
		libc_flag_resource = 1u << 13,//creates/owns a handle
		libc_flag_wide = 1u << 14,//wide character API
		libc_flag_deprecated = 1u << 15,//legacy C interface
		libc_flag_nondeterministic = 1u << 16,//rand/time/address dependent
		libc_flag_io = 1u << 17//stdout/stderr/stdin interaction
	};

	enum LibcArgMode
	{
		libc_arg_in = 0,
		libc_arg_out,
		libc_arg_inout
	};

	struct LibcParam
	{
		LibcType type;
		LibcArgMode mode;
		const char *name;
	};

	struct LibcValue
	{
		LibcType type;
		long long i;
		unsigned long long u;
		long double r;
		std::string s;
		std::vector<unsigned char> b;

		LibcValue() :type(libc_void), i(0), u(0), r(0) {}

		static LibcValue makeInt(long long v)
		{
			LibcValue x; x.type = libc_int; x.i = v; return x;
		}
		static LibcValue makeUInt(unsigned long long v)
		{
			LibcValue x; x.type = libc_uint; x.u = v; return x;
		}
		static LibcValue makeReal(long double v)
		{
			LibcValue x; x.type = libc_real; x.r = v; return x;
		}
		static LibcValue makeBool(bool v)
		{
			LibcValue x; x.type = libc_bool; x.i = v ? 1 : 0; return x;
		}
		static LibcValue makeString(const std::string &v)
		{
			LibcValue x; x.type = libc_string; x.s = v; return x;
		}
		static LibcValue makeBytes(const std::vector<unsigned char> &v)
		{
			LibcValue x; x.type = libc_bytes; x.b = v; return x;
		}
		static LibcValue makeHandle(long long id)
		{
			LibcValue x; x.type = libc_handle; x.i = id; return x;
		}

		bool isNull() const;
		bool isIntegral() const;
		bool isNumber() const;
		bool isStringLike() const;
		long long asInt() const;
		unsigned long long asUInt() const;
		long double asReal() const;
		std::string asString() const;
		std::vector<unsigned char> asBytes() const;
		bool asBool() const;
		std::string typeName() const;
		std::string describe() const;
	};

	struct LibcResult
	{
		int status;
		int err;
		bool err_captured;//thunk captured errno immediately after the C call
		LibcValue value;
		std::string output;
		std::vector<LibcValue> outputs;//out-parameter values, in declaration order

		LibcResult() :status(-1), err(0), err_captured(false) {}
	};

	class ClibcRegistry;

	//Per-invocation context.  Thunks use ctx->handles for FILE*/memory handles,
	//ctx->registry for dynamic function-name dispatch (libc_call) and
	//ctx->user for the owning signature's adapter context (R11).
	struct LibcContext
	{
		ClibcHandles *handles;
		size_t max_output;
		ClibcRegistry *registry;
		void *user;

		LibcContext() :handles(nullptr), max_output(0), registry(nullptr), user(nullptr) {}
	};

	typedef int (*LibcThunk)(const std::vector<LibcValue> &, LibcResult &, LibcContext *);

	struct LibcSignature
	{
		const char *alias;
		const char *header;
		const char *package;
		const char *category;
		const char *summary;
		unsigned int flags;
		LibcType ret_type;
		int argc;//fixed parameter count; for variadic, minimum required args
		bool variadic;
		const LibcParam *params;
		LibcThunk thunk;
		void *user;//optional per-signature context (used by runtime adapters)
	};

	class ClibcRegistry
	{
	public:
		ClibcRegistry();
		void add(const LibcSignature &sig);

		//Resolve by alias + typed args.  Optional header/package pin the
		//symbol origin (C allows e.g. cstdlib.abs vs math.abs).  Returns the
		//best-scoring bound signature or nullptr.
		const LibcSignature *find(const char *alias, const std::vector<LibcValue> &args,
			const char *header = nullptr, const char *package = nullptr) const;
		std::vector<const LibcSignature *> find_all(const char *alias,
			const char *header = nullptr, const char *package = nullptr) const;

		//Invoke: clears result, resolves, zeroes errno, runs the thunk, captures
		//errno and handles.  Unknown alias / unbound signature returns -1.
		int invoke(const char *alias, const std::vector<LibcValue> &args,
			LibcResult &result, const char *header = nullptr, const char *package = nullptr);

		//Human or JSON introspection.
		std::string describe(const char *alias, bool json = false) const;
		std::string list(const char *package = nullptr, const char *category = nullptr,
			bool callable_only = false, bool json = false) const;
		std::string signature_text(const LibcSignature &sig) const;
		std::string value_text(const LibcValue &v) const;

		size_t size() const { return this->sigs.size(); }
		size_t bound_size() const;
		const std::vector<LibcSignature> &all() const { return this->sigs; }
		ClibcHandles &handles() { return this->handles_; }
		const ClibcHandles &handles() const { return this->handles_; }

		static unsigned int match_score(const LibcSignature &sig, const std::vector<LibcValue> &args);

	private:
		std::vector<LibcSignature> sigs;
		std::unordered_map<std::string, std::vector<size_t> > alias_index;
		ClibcHandles handles_;
	};

}

using namespace n_libc;

#endif
