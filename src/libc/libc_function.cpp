#include "libc_function.h"

#include "object/object.h"

#include <cerrno>
#include <climits>
#include <cstring>
#include <sstream>

namespace n_libc {

namespace {

static std::string json_escape(const std::string &in)
{
	std::ostringstream os;

	for (size_t i = 0; i < in.size(); ++i)
	{
		unsigned char c = (unsigned char)in[i];

		switch (c)
		{
		case '\\': os << "\\\\"; break;
		case '"': os << "\\\""; break;
		case '\n': os << "\\n"; break;
		case '\r': os << "\\r"; break;
		case '\t': os << "\\t"; break;
		default:
			if (c < 0x20)
			{
				char buf[8];

				std::snprintf(buf, sizeof(buf), "\\u%04x", c);
				os << buf;
			}
			else os << (char)c;
			break;
		}
	}
	return os.str();
}

static std::string arg_text(const LibcValue &v)
{
	std::ostringstream os;

	switch (v.type)
	{
	case libc_string: return v.s;
	case libc_bytes: return std::string(v.b.begin(), v.b.end());
	case libc_int: return std::to_string(v.i);
	case libc_uint: return std::to_string(v.u);
	case libc_real: os << (double)v.r; return os.str();
	case libc_bool: return v.i ? "1" : "0";
	case libc_handle: return std::to_string(v.i);
	case libc_void:
	default: return std::string();
	}
}

struct ExFuncAdapter : ClibcRuntimeAdapter
{
	n_object::Object *object;
	MyFunc func;

	ExFuncAdapter() :object(nullptr), func(nullptr) {}
};

struct ActionAdapter : ClibcRuntimeAdapter
{
	n_object::Object *object;
	ACTION_T action;
	std::string word;
	const Action *row;

	ActionAdapter() :object(nullptr), action(0), row(nullptr) {}
};

static int ex_func_thunk(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	ExFuncAdapter *a = ctx == nullptr ? nullptr : (ExFuncAdapter *)ctx->user;

	if (a == nullptr || a->func == nullptr) { errno = ENOENT; return -1; }
	if (args.size() > 1) { errno = EINVAL; return -1; }
	int rc;
	if (args.empty()) rc = a->func(nullptr);
	else
	{
		std::string s = arg_text(args[0]);
		std::vector<char> buf(s.begin(), s.end());

		buf.push_back('\0');
		rc = a->func(&buf[0]);
	}
	result.value = LibcValue::makeInt(rc);
	result.err = errno;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int action_thunk(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	ActionAdapter *a = ctx == nullptr ? nullptr : (ActionAdapter *)ctx->user;

	if (a == nullptr || a->object == nullptr) { errno = ENOENT; return -1; }
	n_object::Object *obj = a->object;
	std::string class_word = obj->alias.empty() ? obj->name : obj->alias;
	std::vector<std::string> words;

	words.push_back(class_word.empty() ? std::string("object") : class_word);
	words.push_back(a->word);
	for (size_t i = 0; i < args.size(); ++i) words.push_back(arg_text(args[i]));
	std::vector<char *> argv;

	for (size_t i = 0; i < words.size(); ++i) argv.push_back(words[i].empty() ? (char *)"" : &words[i][0]);
	argv.push_back(nullptr);
	ACTION_T saved_action = obj->action;
	int saved_ret = obj->main_return_value;

	obj->action = a->action;
	int rc = obj->set_action_parameter((int)words.size(), &argv[0]);

	if (rc == 0) rc = obj->do_action((void *)a->row);
	obj->action = saved_action;
	obj->main_return_value = saved_ret;
	result.value = LibcValue::makeInt(rc);
	result.err = errno;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static bool action_end(const Action &a)
{
	return (a.t == 0 && a.action_class == 0 && a.name == nullptr);
}

} // namespace

ClibcFunctionHub::ClibcFunctionHub() :registry_(nullptr)
{
}

ClibcFunctionHub::~ClibcFunctionHub()
{
}

ClibcFunctionHub &ClibcFunctionHub::global()
{
	static ClibcFunctionHub hub;

	return hub;
}

void ClibcFunctionHub::Entry::bind()
{
	this->sig.alias = this->alias.c_str();
	this->sig.header = this->header.c_str();
	this->sig.package = this->package.c_str();
	this->sig.category = this->category.c_str();
	this->sig.summary = this->summary.c_str();
	this->sig.params = this->params.empty() ? nullptr : this->params.data();
	this->sig.user = this->adapter ? (void *)this->adapter.get() : this->user;
}

bool ClibcFunctionHub::name_taken(const std::string &name) const
{
	if (name.empty()) return true;
	if (this->registry_ != nullptr && !this->registry_->find_all(name.c_str()).empty()) return true;
	for (std::list<Entry>::const_iterator it = this->entries_.begin(); it != this->entries_.end(); ++it)
	{
		if (it->alias == name) return true;
	}
	return false;
}

bool ClibcFunctionHub::add_entry(Entry &entry)
{
	if (this->name_taken(entry.alias)) return false;
	this->entries_.push_back(entry);
	Entry &stored = this->entries_.back();

	stored.bind();
	if (this->registry_ != nullptr)
	{
		this->registry_->add(stored.sig);
		stored.active = true;
	}
	else
	{
		stored.active = true;
	}
	return true;
}

bool ClibcFunctionHub::add(const std::string &name, int argc, const LibcParam *params,
	LibcType ret_type, LibcThunk thunk, unsigned int flags, const std::string &summary,
	bool variadic, const std::string &package, const std::string &category,
	const std::string &header, void *user, std::shared_ptr<ClibcRuntimeAdapter> adapter)
{
	std::vector<LibcParam> v;

	if (argc > 0 && params != nullptr) v.assign(params, params + argc);
	return this->add(name, v, ret_type, thunk, flags, summary, variadic, package, category, header, user, adapter);
}

bool ClibcFunctionHub::add(const std::string &name, const std::vector<LibcParam> &params,
	LibcType ret_type, LibcThunk thunk, unsigned int flags, const std::string &summary,
	bool variadic, const std::string &package, const std::string &category,
	const std::string &header, void *user, std::shared_ptr<ClibcRuntimeAdapter> adapter)
{
	if (name.empty() || thunk == nullptr) return false;

	Entry e;

	e.alias = name;
	e.header = header;
	e.package = package;
	e.category = category;
	e.summary = summary.empty() ? ("runtime function " + name) : summary;
	e.params = params;
	e.adapter = adapter;
	e.user = user;
	e.sig.flags = flags;
	e.sig.ret_type = ret_type;
	e.sig.argc = (int)params.size();
	e.sig.variadic = variadic;
	e.sig.thunk = thunk;
	e.sig.params = nullptr;
	e.sig.user = nullptr;
	e.active = false;
	return this->add_entry(e);
}

bool ClibcFunctionHub::add_raw(const std::string &name, int (*fn)(void *), const std::string &summary,
	unsigned int flags)
{
	if (fn == nullptr) return false;
	std::shared_ptr<ExFuncAdapter> adapter(new ExFuncAdapter());

	adapter->object = nullptr;
	adapter->func = fn;
	return this->add(name, 0, nullptr, libc_int, ex_func_thunk, flags,
		summary.empty() ? ("raw function " + name) : summary, true, "runtime", "runtime",
		"libc-runtime.h", adapter.get(), adapter);
}

int ClibcFunctionHub::bind_object(n_object::Object *object, const std::string &prefix,
	unsigned int flags, bool bind_actions, bool bind_ex_func)
{
	if (object == nullptr) return -1;

	int added = 0;
	std::string base = prefix;

	if (base.empty())
	{
		std::string role = object->alias.empty() ? object->name : object->alias;

		base = (role.empty() ? std::string("object") : role) + "_";
	}

	if (bind_ex_func)
	{
		for (std::list<Cmyfunc>::const_iterator it = object->ex_func.begin(); it != object->ex_func.end(); ++it)
		{
			if (it->p_func == nullptr || it->name.empty()) continue;
			std::vector<std::string> names;

			names.push_back(it->name);
			if (!it->alias.empty() && it->alias != it->name) names.push_back(it->alias);
			for (size_t k = 0; k < names.size(); ++k)
			{
				std::shared_ptr<ExFuncAdapter> adapter(new ExFuncAdapter());

				adapter->object = object;
				adapter->func = it->p_func;
				if (this->add(base + names[k], 0, nullptr, libc_int, ex_func_thunk, flags,
					"Object ex_func " + std::string(object->name) + "." + names[k] + "()", true,
					"runtime", "object-bridge", "libc-runtime.h", adapter.get(), adapter))
					++added;
			}
		}
	}

	if (bind_actions && object->action_table != nullptr)
	{
		for (int i = 0; i < object->count_of_action_table; ++i)
		{
			const Action &row = object->action_table[i];

			if (action_end(row)) break;
			if (row.name == nullptr || row.name[0] == '\0') continue;
			if (row.name[0] == '-') continue;//skip -h/--help aliases
			std::shared_ptr<ActionAdapter> adapter(new ActionAdapter());

			adapter->object = object;
			adapter->action = row.t;
			adapter->word = row.name;
			adapter->row = &row;
			if (this->add(base + row.name, 0, nullptr, libc_int, action_thunk, flags,
				std::string("Object action ") + (object->alias.empty() ? object->name : object->alias) + "." + row.name,
				true, "runtime", "object-bridge", "libc-runtime.h", adapter.get(), adapter))
				++added;
		}
	}
	return added;
}

int ClibcFunctionHub::import(const ClibcFunctionHub &source)
{
	if (this == &source) return 0;

	int n = 0;

	for (std::list<Entry>::const_iterator it = source.entries_.begin(); it != source.entries_.end(); ++it)
	{
		Entry e;

		e.alias = it->alias;
		e.header = it->header;
		e.package = it->package;
		e.category = it->category;
		e.summary = it->summary;
		e.params = it->params;
		e.sig = it->sig;
		e.sig.alias = nullptr;
		e.sig.params = nullptr;
		e.sig.user = nullptr;
		e.adapter = it->adapter;
		e.user = it->user;
		e.active = false;
		if (this->name_taken(e.alias)) continue;
		this->entries_.push_back(e);
		Entry &stored = this->entries_.back();

		stored.bind();
		if (this->registry_ != nullptr)
		{
			this->registry_->add(stored.sig);
			stored.active = true;
		}
		else stored.active = true;
		++n;
	}
	return n;
}

void ClibcFunctionHub::attach(ClibcRegistry *registry)
{
	if (this->registry_ == registry) return;
	this->registry_ = registry;
	for (std::list<Entry>::iterator it = this->entries_.begin(); it != this->entries_.end(); ++it)
	{
		it->active = false;
		if (registry == nullptr) continue;
		it->bind();
		if (!registry->find_all(it->alias.c_str()).empty()) continue;//libc/other names win
		registry->add(it->sig);
		it->active = true;
	}
}

size_t ClibcFunctionHub::size() const
{
	size_t n = 0;

	for (std::list<Entry>::const_iterator it = this->entries_.begin(); it != this->entries_.end(); ++it)
		if (it->active) ++n;
	return n;
}

bool ClibcFunctionHub::has(const std::string &name) const
{
	for (std::list<Entry>::const_iterator it = this->entries_.begin(); it != this->entries_.end(); ++it)
		if (it->active && it->alias == name) return true;
	return false;
}

std::vector<const LibcSignature *> ClibcFunctionHub::all() const
{
	std::vector<const LibcSignature *> out;

	for (std::list<Entry>::const_iterator it = this->entries_.begin(); it != this->entries_.end(); ++it)
		if (it->active) out.push_back(&it->sig);
	return out;
}

std::string ClibcFunctionHub::list(const ClibcRegistry *registry, bool json) const
{
	std::ostringstream os;
	size_t shown = 0;

	if (json) os << "{\"functions\":[";
	for (std::list<Entry>::const_iterator it = this->entries_.begin(); it != this->entries_.end(); ++it)
	{
		if (!it->active) continue;
		std::string sig_text;

		if (registry != nullptr) sig_text = registry->signature_text(it->sig);
		else
		{
			std::ostringstream s;

			s << it->alias << "(" << it->params.size() << (it->sig.variadic ? "+" : "") << " args)";
			sig_text = s.str();
		}
		if (json)
		{
			if (shown != 0) os << ",";
			os << "{\"alias\":\"" << json_escape(it->alias) << "\",\"signature\":\"" << json_escape(sig_text)
				<< "\",\"summary\":\"" << json_escape(it->summary) << "\",\"flags\":" << it->sig.flags
				<< ",\"kind\":\"runtime\"}";
		}
		else
		{
			os << "fn " << sig_text;
			if (!it->summary.empty()) os << "  " << it->summary;
			os << "\n";
		}
		++shown;
	}
	if (json) os << "],\"count\":" << shown << "}";
	return os.str();
}

}
