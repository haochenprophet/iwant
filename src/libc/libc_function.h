#ifndef LIBC_FUNCTION_H
#define LIBC_FUNCTION_H

#include "libc_registry.h"

#include <cstddef>
#include <list>
#include <memory>
#include <string>
#include <vector>

namespace n_object {
	class Object;
}

namespace n_libc {

	//Base class for per-signature adapter contexts owned by ClibcFunctionHub.
	//LibcContext::user points at the adapter while a runtime thunk runs.
	struct ClibcRuntimeAdapter
	{
		virtual ~ClibcRuntimeAdapter() {}
	};

	//Runtime function hub: function-name association for compiled functions.
	//
	//libc itself already exposes 407 signatures by function name in
	//ClibcRegistry.  The hub adds a second, open-ended namespace for functions
	//compiled into the running program (C/C++ modules, Object ex_func, class
	//action tables) and registers them into a ClibcRegistry so the CLI `call`,
	//direct function-name CLI dispatch, `functions` introspection and the
	//interpreter scripts can invoke them without knowing a class name.
	//
	//Naming and precedence:
	//  * runtime aliases must be unique; when attached, aliases already present
	//    in the libc registry are rejected (libc keeps its names);
	//  * function names are identifiers by convention; bind_object prefixes with
	//    "<alias>_" by default (e.g. file_count) so scripts can call them;
	//  * bound Object functions/actions default to unsafe/io flags; scripts must
	//    run with allow-unsafe unless the binder passes explicit lower flags.
	class ClibcFunctionHub
	{
	public:
		ClibcFunctionHub();
		~ClibcFunctionHub();
		ClibcFunctionHub(const ClibcFunctionHub &) = delete;
		ClibcFunctionHub &operator = (const ClibcFunctionHub &) = delete;

		//Attach to a registry: register all entries (idempotent); collisions
		//with names already present in the registry are skipped (libc wins).
		void attach(ClibcRegistry *registry);
		bool attached() const { return this->registry_ != nullptr; }

		//Register a typed runtime function.  name is the function name; flags
		//use libc_flag_* capability bits (0 = no special capability); params
		//may be empty for 0 fixed args; variadic=true means "at least argc
		//fixed args followed by any values".  header/package/category default
		//to runtime metadata.  user/adapter are for internal adapters (or
		//advanced embedders) and are passed as LibcContext::user.
		bool add(const std::string &name, int argc, const LibcParam *params,
			LibcType ret_type, LibcThunk thunk, unsigned int flags = 0,
			const std::string &summary = "", bool variadic = false,
			const std::string &package = "runtime", const std::string &category = "runtime",
			const std::string &header = "libc-runtime.h", void *user = nullptr,
			std::shared_ptr<ClibcRuntimeAdapter> adapter = std::shared_ptr<ClibcRuntimeAdapter>());
		bool add(const std::string &name, const std::vector<LibcParam> &params,
			LibcType ret_type, LibcThunk thunk, unsigned int flags = 0,
			const std::string &summary = "", bool variadic = false,
			const std::string &package = "runtime", const std::string &category = "runtime",
			const std::string &header = "libc-runtime.h", void *user = nullptr,
			std::shared_ptr<ClibcRuntimeAdapter> adapter = std::shared_ptr<ClibcRuntimeAdapter>());

		//Bind a C/C++ MyFunc-style handler: int fn(void* arg).  The generated
		//function accepts 0 or 1 argument; a string/bytes argument is passed as
		//a NUL-terminated buffer (0 args passes nullptr).
		bool add_raw(const std::string &name, int (*fn)(void *), const std::string &summary = "",
			unsigned int flags = libc_flag_io | libc_flag_unsafe);

		//Expose an Object's ex_func entries and/or action-table words by
		//function name.  Default prefix is "<alias>_" (or "<name>_"), so class
		//"file" action "count" becomes function "file_count".  Returns the
		//number of functions bound (0 if none/collisions), -1 for a null object.
		int bind_object(n_object::Object *object, const std::string &prefix = "",
			unsigned int flags = libc_flag_io | libc_flag_unsafe,
			bool bind_actions = true, bool bind_ex_func = true);

		//Copy entries from another hub (typically ClibcFunctionHub::global())
		//before or after attach; duplicates are skipped.  Returns count copied.
		int import(const ClibcFunctionHub &source);

		size_t size() const;
		bool has(const std::string &name) const;
		std::vector<const LibcSignature *> all() const;
		std::string list(const ClibcRegistry *registry = nullptr, bool json = false) const;

		//Process-wide registration target for compiled modules.  Registration
		//macros below add to this hub; each Clibc imports it at construction.
		static ClibcFunctionHub &global();

	private:
		struct Entry
		{
			std::string alias;
			std::string header;
			std::string package;
			std::string category;
			std::string summary;
			std::vector<LibcParam> params;
			LibcSignature sig;
			std::shared_ptr<ClibcRuntimeAdapter> adapter;
			void *user;
			bool active;

			Entry() :user(nullptr), active(false) { sig.alias = nullptr; }
			void bind();
		};

		bool name_taken(const std::string &name) const;
		bool add_entry(Entry &entry);

		ClibcRegistry *registry_;
		std::list<Entry> entries_;
	};

}

//Register a compiled runtime function into the process-wide hub.  token is the
//function name (identifier, e.g. libc_add); params is a LibcParam[] or nullptr.
#define LIBC_REGISTER_FUNCTION(token, argc, params, ret, thunk, flags, summary) \
	static const bool libc_runtime_reg_##token = ::n_libc::ClibcFunctionHub::global().add( \
		#token, (argc), (params), (ret), (thunk), (flags), (summary))

#define LIBC_REGISTER_VARIADIC_FUNCTION(token, argc, params, ret, thunk, flags, summary) \
	static const bool libc_runtime_reg_##token = ::n_libc::ClibcFunctionHub::global().add( \
		#token, (argc), (params), (ret), (thunk), (flags), (summary), true)

using namespace n_libc;

#endif
