#include "tree_db.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#if WINDOWS_OS
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <process.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace n_tree_db {

	//Hard limits shared by the in-memory store and the text format.
	static const size_t db_max_nodes = 1000000;
	static const size_t db_max_label = 1048576;
	static const size_t db_max_file_bytes = (size_t)256 * 1024 * 1024;
	static const size_t db_node_fields = 7;
	static const size_t db_node_fields_v2 = 9;
	static const char db_format_name[] = "tree-db/1";
	static const char db_format_v2_name[] = "tree-db/2";

	struct Db_field
	{
		const char *ptr;
		size_t len;
	};

	//Append a signed 64-bit decimal without depending on stream locale. Manual
	//digit extraction avoids per-field snprintf overhead on large documents
	//(O13); LLONG_MIN is handled through its unsigned magnitude.
	static void db_append_ll(std::string &out, long long value)
	{
		char buf[24];
		size_t n = 0;
		unsigned long long mag = (value < 0)
			? (unsigned long long)(-(value + 1)) + 1ULL
			: (unsigned long long)value;

		do
		{
			buf[n++] = (char)('0' + (mag % 10ULL));
			mag /= 10ULL;
		} while (mag != 0);
		if (value < 0) buf[n++] = '-';
		while (n > 0) out.push_back(buf[--n]);
	}

	//Append an unsigned count; the caller guarantees it fits a size_t.
	static void db_append_size(std::string &out, size_t value)
	{
		char buf[24];
		size_t n = 0;
		unsigned long long mag = (unsigned long long)value;

		do
		{
			buf[n++] = (char)('0' + (mag % 10ULL));
			mag /= 10ULL;
		} while (mag != 0);
		while (n > 0) out.push_back(buf[--n]);
	}

	//Labels travel as lowercase hex bytes ("-" for the empty label), so every
	//byte value (NUL, CR/LF, spaces, high bytes) survives without escaping.
	static void db_append_label(std::string &out, const std::string &label)
	{
		static const char hex_digits[] = "0123456789abcdef";
		size_t i;

		if (label.empty())
		{
			out.push_back('-');
			return;
		}
		out.reserve(out.size() + label.size() * 2);
		for (i = 0; i < label.size(); ++i)
		{
			unsigned char c = (unsigned char)label[i];

			out.push_back(hex_digits[(c >> 4) & 0x0f]);
			out.push_back(hex_digits[c & 0x0f]);
		}
	}

	//Split a line into space/tab separated fields without copying. Returns the
	//field count, or max_fields + 1 as soon as the line has more fields than the
	//caller accepts. The caller has already rejected leading/trailing
	//whitespace, so every field is non-empty.
	static size_t db_split_fields(const char *line, size_t len, Db_field *fields, size_t max_fields)
	{
		size_t count = 0;
		size_t i = 0;

		while (i < len)
		{
			size_t start;

			while (i < len && (line[i] == ' ' || line[i] == '\t')) ++i;
			if (i >= len) break;
			start = i;
			while (i < len && line[i] != ' ' && line[i] != '\t') ++i;
			if (count < max_fields)
			{
				fields[count].ptr = line + start;
				fields[count].len = i - start;
			}
			++count;
			if (count > max_fields) return max_fields + 1;
		}
		return count;
	}

	static bool db_field_equals(const Db_field &field, const char *text)
	{
		size_t len = std::strlen(text);

		return field.len == len && std::memcmp(field.ptr, text, len) == 0;
	}

	//Strict signed decimal: an optional '-' and at least one digit, nothing
	//else. Leading whitespace, '+', hex prefixes and trailing junk are rejected.
	//Manual parsing over the delimited field avoids strtoll/errno overhead and
	//never scans past the field boundary (O13); overflow is detected exactly
	//against LLONG_MIN (magnitude 2^63) / LLONG_MAX.
	static bool db_parse_ll(const Db_field &field, long long &value)
	{
		size_t i = 0;
		bool neg = false;
		unsigned long long acc = 0;
		unsigned long long limit;

		if (field.len == 0) return false;
		if (field.ptr[0] == '-')
		{
			if (field.len < 2) return false;
			neg = true;
			i = 1;
		}
		limit = neg ? 9223372036854775808ULL : 9223372036854775807ULL;
		for (; i < field.len; ++i)
		{
			unsigned char c = (unsigned char)field.ptr[i];
			unsigned long long d;

			if (c < '0' || c > '9') return false;
			d = (unsigned long long)(c - '0');
			if (acc > (limit - d) / 10ULL) return false;
			acc = acc * 10ULL + d;
		}
		if (neg)
		{
			if (acc == 9223372036854775808ULL) value = LLONG_MIN;
			else value = -(long long)acc;
		}
		else
		{
			value = (long long)acc;
		}
		return true;
	}

	//Strict non-negative decimal for the node count: digits only (so '-' and
	//'+' are rejected), no overflow, must fit size_t and the caller's limit.
	static bool db_parse_size(const Db_field &field, size_t &value, size_t limit)
	{
		size_t i;
		unsigned long long acc = 0;
		unsigned long long max_value = (unsigned long long)(size_t)-1;

		if (field.len == 0) return false;
		for (i = 0; i < field.len; ++i)
		{
			unsigned char c = (unsigned char)field.ptr[i];
			unsigned long long d;

			if (c < '0' || c > '9') return false;
			d = (unsigned long long)(c - '0');
			if (acc > (max_value - d) / 10ULL) return false;
			acc = acc * 10ULL + d;
		}
		if (acc > (unsigned long long)limit) return false;
		value = (size_t)acc;
		return true;
	}

	static int db_hex_value(char c)
	{
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'a' && c <= 'f') return c - 'a' + 10;
		if (c >= 'A' && c <= 'F') return c - 'A' + 10;
		return -1;
	}

	//Decode the label field: "-" means empty, otherwise an even number of hex
	//digits (either case) of at most 2 * 1 MiB. Invalid input leaves label empty.
	static bool db_parse_label(const Db_field &field, std::string &label)
	{
		size_t i;

		label.clear();
		if (field.len == 1 && field.ptr[0] == '-') return true;
		if (field.len == 0 || (field.len & 1) != 0) return false;
		if (field.len > db_max_label * 2) return false;
		for (i = 0; i < field.len; ++i)
		{
			if (db_hex_value(field.ptr[i]) < 0) return false;
		}
		label.resize(field.len / 2);
		for (i = 0; i < label.size(); ++i)
		{
			label[i] = (char)((db_hex_value(field.ptr[i * 2]) << 4) |
				db_hex_value(field.ptr[i * 2 + 1]));
		}
		return true;
	}

	//Record a short reason (plus the 1-based line when known) and return false.
	static bool db_fail(std::string *err, const char *reason, size_t line)
	{
		if (err != nullptr)
		{
			char buf[64];
			int n;

			err->assign(reason);
			if (line > 0)
			{
				n = std::snprintf(buf, sizeof(buf), " at line %llu", (unsigned long long)line);
				if (n > 0) err->append(buf, (size_t)n);
			}
		}
		return false;
	}

	//Record a file-system failure using the captured errno value.
	static bool db_fail_errno(std::string *err, const char *action, const std::string &path, int code)
	{
		const char *message;

		if (code == 0) code = EIO;
		message = std::strerror(code);
		if (message == nullptr) message = "error";
		if (err != nullptr)
		{
			char buf[32];
			int n = std::snprintf(buf, sizeof(buf), "%d", code);

			err->assign(action);
			err->append(" '");
			err->append(path);
			err->append("': ");
			err->append(message);
			if (n > 0)
			{
				err->append(" (errno ");
				err->append(buf, (size_t)n);
				err->push_back(')');
			}
		}
		return false;
	}

	//Write the whole buffer, tolerating short writes and EINTR. Returns false
	//with errno set (or 0, treated as EIO) on a hard write error.
	static bool db_write_all(std::FILE *fp, const char *data, size_t size)
	{
		size_t offset = 0;

		while (offset < size)
		{
			size_t put = std::fwrite(data + offset, 1, size - offset, fp);

			if (put == 0)
			{
				if (std::ferror(fp) && errno == EINTR)
				{
					std::clearerr(fp);
					continue;
				}
				return false;
			}
			offset += put;
		}
		return true;
	}

	//Build a same-directory temp path with a process-unique attempt suffix.
	//The file is always opened with O_EXCL/CREATE_NEW, so a pre-existing file
	//or symlink (including the legacy "<path>.tmp" name) is never followed or
	//overwritten.
	static std::string db_temp_path(const std::string &path, int attempt)
	{
		char suffix[64];
		unsigned long long pid =
#if WINDOWS_OS
			(unsigned long long)(unsigned int)_getpid();
#else
			(unsigned long long)(unsigned int)getpid();
#endif
		std::snprintf(suffix, sizeof(suffix), ".tmp.%llu.%d", pid, attempt);
		return path + suffix;
	}

	//Try to create one exclusive temp file. Returns nullptr with *code set on
	//failure (EEXIST means the caller should try the next attempt).
	static std::FILE *db_open_exclusive_temp(const std::string &temp, int &code)
	{
		int fd;
		std::FILE *fp;

		code = 0;
#if WINDOWS_OS
		fd = _open(temp.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY,
			_S_IREAD | _S_IWRITE);
#else
		fd = open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0666);
#endif
		if (fd < 0)
		{
			code = errno;
			return nullptr;
		}
#if WINDOWS_OS
		fp = _fdopen(fd, "wb");
#else
		fp = fdopen(fd, "wb");
#endif
		if (fp == nullptr)
		{
			code = errno;
#if WINDOWS_OS
			_close(fd);
#else
			close(fd);
#endif
			//The exclusive file was created but cannot be wrapped; do not leave
			//an empty temp file behind on this failure path.
			std::remove(temp.c_str());
		}
		return fp;
	}

#if WINDOWS_OS
	//Record a Win32 failure from GetLastError (used for the atomic replace).
	static bool db_fail_win(std::string *err, const char *action, const std::string &path,
		unsigned long code)
	{
		if (err != nullptr)
		{
			char buf[32];
			int n = std::snprintf(buf, sizeof(buf), "%lu", code);

			err->assign(action);
			err->append(" '");
			err->append(path);
			err->append("': windows error ");
			if (n > 0) err->append(buf, (size_t)n);
		}
		return false;
	}
#endif
}

Ctree_db_node::Ctree_db_node()
{
	this->id = 0;
	this->parent = 0;
	this->value = 0;
	this->type = 0;
	this->property = 0;
}

Ctree_db::Node::Node()
{
	this->id = 0;
	this->parent = 0;
	this->value = 0;
	this->type = 0;
	this->property = 0;
}

int Ctree_db::my_init(void *p)
{
	(void)p;
	this->name = "Ctree_db";
	this->alias = "tree_db";
	return 0;
}

Ctree_db::Ctree_db()
{
	this->next_id_value = 1;
	this->my_init();
}

//Deep copy: the containers own their nodes, so member copy duplicates the
//whole forest and both secondary indexes; next_id_value is preserved.
Ctree_db::Ctree_db(const Ctree_db &other)
	: nodes(other.nodes), roots_list(other.roots_list), by_label(other.by_label),
	by_value(other.by_value), next_id_value(other.next_id_value)
{
	this->my_init();
}

void Ctree_db::swap_state(Ctree_db &other) noexcept
{
	this->nodes.swap(other.nodes);
	this->roots_list.swap(other.roots_list);
	this->by_label.swap(other.by_label);
	this->by_value.swap(other.by_value);
	std::swap(this->next_id_value, other.next_id_value);
}

Ctree_db &Ctree_db::operator = (const Ctree_db &other)
{
	if (this != &other)
	{
		//Copy-and-swap: a throwing deep copy leaves *this untouched.
		Ctree_db tmp(other);

		this->swap_state(tmp);
	}
	return *this;
}

Ctree_db::~Ctree_db()
{
}

//Format identifier used by the serialized document header.
const char *Ctree_db::format()
{
	return db_format_name;
}

const char *Ctree_db::format_v2()
{
	return db_format_v2_name;
}

//Insert one node. All rejection checks run before the map/roots/indexes are
//touched, so a failed add leaves the store untouched. Ids are allocated from
//next_id_value, which is raised only after the node is fully linked.
long long Ctree_db::add_node(long long parent, long long value, const std::string &label,
	int type, int property)
{
	return this->add_node_impl(parent, value, label, type, property, tree_payload());
}

long long Ctree_db::add_node(long long parent, const tree_payload &payload,
	const std::string &label, int type, int property)
{
	return this->add_node_impl(parent, 0, label, type, property, payload);
}

long long Ctree_db::add_node(long long parent, tree_payload &&payload,
	const std::string &label, int type, int property)
{
	return this->add_node_impl(parent, 0, label, type, property, std::move(payload));
}

long long Ctree_db::add_node_impl(long long parent, long long value, const std::string &label,
	int type, int property, tree_payload payload)
{
	std::map<long long, Node>::iterator parent_it = this->nodes.end();
	std::pair<std::map<long long, Node>::iterator, bool> inserted;
	long long id;
	Node node;

	if (label.size() > db_max_label) return -1;
	if (this->nodes.size() >= db_max_nodes) return -1;
	if (this->next_id_value < 1 || this->next_id_value > LLONG_MAX - 1) return -1;
	if (parent != 0)
	{
		parent_it = this->nodes.find(parent);
		if (parent_it == this->nodes.end()) return -1;
	}
	id = this->next_id_value;
	if (this->nodes.find(id) != this->nodes.end()) return -1;
	node.id = id;
	node.parent = parent;
	node.value = value;
	node.type = type;
	node.property = property;
	node.label = label;
	node.payload = std::move(payload);
	inserted = this->nodes.emplace(id, std::move(node));
	if (!inserted.second) return -1;
	if (parent == 0)
		this->roots_list.push_back(id);
	else
		parent_it->second.children.push_back(id);
	this->insert_indexes(id, inserted.first->second);
	this->next_id_value++;
	return id;
}

long long Ctree_db::add_root(long long value, const std::string &label, int type, int property)
{
	return this->add_node(0, value, label, type, property);
}

long long Ctree_db::add_child(long long parent, long long value, const std::string &label,
	int type, int property)
{
	return this->add_node(parent, value, label, type, property);
}

long long Ctree_db::add_root(const tree_payload &payload, const std::string &label,
	int type, int property)
{
	return this->add_node(0, payload, label, type, property);
}

long long Ctree_db::add_root(tree_payload &&payload, const std::string &label,
	int type, int property)
{
	return this->add_node(0, std::move(payload), label, type, property);
}

long long Ctree_db::add_child(long long parent, const tree_payload &payload,
	const std::string &label, int type, int property)
{
	return this->add_node(parent, payload, label, type, property);
}

long long Ctree_db::add_child(long long parent, tree_payload &&payload,
	const std::string &label, int type, int property)
{
	return this->add_node(parent, std::move(payload), label, type, property);
}

bool Ctree_db::contains(long long id) const
{
	return this->nodes.find(id) != this->nodes.end();
}

size_t Ctree_db::size() const
{
	return this->nodes.size();
}

size_t Ctree_db::root_count() const
{
	return this->roots_list.size();
}

bool Ctree_db::empty() const
{
	return this->nodes.empty();
}

long long Ctree_db::next_id() const
{
	return this->next_id_value;
}

void Ctree_db::clear()
{
	this->nodes.clear();
	this->roots_list.clear();
	this->by_label.clear();
	this->by_value.clear();
	this->next_id_value = 1;
}

bool Ctree_db::get_node(long long id, Ctree_db_node &out) const
{
	std::map<long long, Node>::const_iterator it = this->nodes.find(id);

	if (it == this->nodes.end()) return false;
	out.id = it->second.id;
	out.parent = it->second.parent;
	out.value = it->second.value;
	out.type = it->second.type;
	out.property = it->second.property;
	out.label = it->second.label;
	out.payload = it->second.payload;
	return true;
}

//Update value/label/type/property of an existing node; parent and children
//are untouched. The old index entries are removed first and the new ones are
//inserted after the fields change, so an oversized label fails before any
//modification.
bool Ctree_db::update_node(long long id, long long value, const std::string &label,
	int type, int property)
{
	std::map<long long, Node>::iterator it;

	if (label.size() > db_max_label) return false;
	it = this->nodes.find(id);
	if (it == this->nodes.end()) return false;
	this->erase_indexes(id, it->second);
	it->second.value = value;
	it->second.label = label;
	it->second.type = type;
	it->second.property = property;
	this->insert_indexes(id, it->second);
	return true;
}

//Change only the value and only the value index entry.
bool Ctree_db::set_value(long long id, long long value)
{
	std::map<long long, Node>::iterator it = this->nodes.find(id);
	std::pair<std::multimap<long long, long long>::iterator,
		std::multimap<long long, long long>::iterator> range;

	if (it == this->nodes.end()) return false;
	range = this->by_value.equal_range(it->second.value);
	for (std::multimap<long long, long long>::iterator mit = range.first;
		mit != range.second; ++mit)
	{
		if (mit->second == id)
		{
			this->by_value.erase(mit);
			break;
		}
	}
	it->second.value = value;
	this->by_value.insert(std::make_pair(value, id));
	return true;
}

//Change only the label and only the label index entry.
bool Ctree_db::set_label(long long id, const std::string &label)
{
	std::map<long long, Node>::iterator it;
	std::pair<std::multimap<std::string, long long>::iterator,
		std::multimap<std::string, long long>::iterator> range;

	if (label.size() > db_max_label) return false;
	it = this->nodes.find(id);
	if (it == this->nodes.end()) return false;
	range = this->by_label.equal_range(it->second.label);
	for (std::multimap<std::string, long long>::iterator mit = range.first;
		mit != range.second; ++mit)
	{
		if (mit->second == id)
		{
			this->by_label.erase(mit);
			break;
		}
	}
	it->second.label = label;
	this->by_label.insert(std::make_pair(label, id));
	return true;
}

//Replace a node's payload (payload is independent of the legacy value/label
//indexes). Unknown ids return false and leave the store untouched.
bool Ctree_db::set_payload(long long id, const tree_payload &payload)
{
	std::map<long long, Node>::iterator it = this->nodes.find(id);

	if (it == this->nodes.end()) return false;
	it->second.payload = payload;
	return true;
}

bool Ctree_db::set_payload(long long id, tree_payload &&payload)
{
	std::map<long long, Node>::iterator it = this->nodes.find(id);

	if (it == this->nodes.end()) return false;
	it->second.payload = std::move(payload);
	return true;
}

bool Ctree_db::get_payload(long long id, tree_payload &out) const
{
	std::map<long long, Node>::const_iterator it = this->nodes.find(id);

	if (it == this->nodes.end()) return false;
	out = it->second.payload;
	return true;
}

const tree_payload *Ctree_db::payload_of(long long id) const
{
	std::map<long long, Node>::const_iterator it = this->nodes.find(id);

	if (it == this->nodes.end()) return nullptr;
	return &it->second.payload;
}

bool Ctree_db::clear_payload(long long id)
{
	std::map<long long, Node>::iterator it = this->nodes.find(id);

	if (it == this->nodes.end()) return false;
	it->second.payload = tree_payload();
	return true;
}

//Remove id from its parent's children list (or from roots_list). The node
//itself stays in nodes; callers either erase it or attach it elsewhere.
void Ctree_db::detach_from_parent(long long id)
{
	std::map<long long, Node>::iterator it = this->nodes.find(id);

	if (it == this->nodes.end()) return;
	if (it->second.parent == 0)
	{
		for (size_t i = 0; i < this->roots_list.size(); ++i)
		{
			if (this->roots_list[i] == id)
			{
				this->roots_list.erase(this->roots_list.begin() + (std::ptrdiff_t)i);
				break;
			}
		}
		return;
	}
	{
		std::map<long long, Node>::iterator parent_it = this->nodes.find(it->second.parent);

		if (parent_it == this->nodes.end()) return;
		for (size_t i = 0; i < parent_it->second.children.size(); ++i)
		{
			if (parent_it->second.children[i] == id)
			{
				parent_it->second.children.erase(
					parent_it->second.children.begin() + (std::ptrdiff_t)i);
				break;
			}
		}
	}
}

//Remove this node's entry from both secondary indexes.
void Ctree_db::erase_indexes(long long id, const Node &node)
{
	std::pair<std::multimap<std::string, long long>::iterator,
		std::multimap<std::string, long long>::iterator> label_range;
	std::pair<std::multimap<long long, long long>::iterator,
		std::multimap<long long, long long>::iterator> value_range;

	label_range = this->by_label.equal_range(node.label);
	for (std::multimap<std::string, long long>::iterator it = label_range.first;
		it != label_range.second; ++it)
	{
		if (it->second == id)
		{
			this->by_label.erase(it);
			break;
		}
	}
	value_range = this->by_value.equal_range(node.value);
	for (std::multimap<long long, long long>::iterator it = value_range.first;
		it != value_range.second; ++it)
	{
		if (it->second == id)
		{
			this->by_value.erase(it);
			break;
		}
	}
}

//Add this node's label and value to the secondary indexes.
void Ctree_db::insert_indexes(long long id, const Node &node)
{
	this->by_label.insert(std::make_pair(node.label, id));
	this->by_value.insert(std::make_pair(node.value, id));
}

//Remove a leaf or, with recursive=true, a whole subtree. The subtree ids are
//collected iteratively before anything is modified and the walk fails without
//side effects if a child link is broken. Large removals rebuild both indexes
//from the surviving nodes once instead of scanning equal-key ranges per node.
bool Ctree_db::remove_node(long long id, bool recursive)
{
	std::map<long long, Node>::iterator it;
	std::vector<long long> doomed;
	std::vector<long long> stack;
	size_t i;
	bool rebuild;

	it = this->nodes.find(id);
	if (it == this->nodes.end()) return false;
	if (!recursive)
	{
		if (!it->second.children.empty()) return false;
		doomed.push_back(id);
	}
	else
	{
		stack.push_back(id);
		while (!stack.empty())
		{
			long long cur = stack.back();
			std::map<long long, Node>::const_iterator cit;
			const std::vector<long long> *children;

			stack.pop_back();
			cit = this->nodes.find(cur);
			if (cit == this->nodes.end()) return false;
			doomed.push_back(cur);
			if (doomed.size() > this->nodes.size()) return false;
			children = &cit->second.children;
			for (i = children->size(); i > 0; --i)
			{
				stack.push_back((*children)[i - 1]);
			}
			if (stack.size() > this->nodes.size()) return false;
		}
	}
	rebuild = (doomed.size() >= 64) || (doomed.size() * 4 >= this->nodes.size());
	this->detach_from_parent(id);
	if (rebuild)
	{
		for (i = 0; i < doomed.size(); ++i)
		{
			this->nodes.erase(doomed[i]);
		}
		this->by_label.clear();
		this->by_value.clear();
		for (it = this->nodes.begin(); it != this->nodes.end(); ++it)
		{
			this->insert_indexes(it->first, it->second);
		}
		return true;
	}
	for (i = 0; i < doomed.size(); ++i)
	{
		it = this->nodes.find(doomed[i]);
		if (it == this->nodes.end()) continue;
		this->erase_indexes(it->first, it->second);
		this->nodes.erase(it);
	}
	return true;
}

//Reparent id under new_parent (0 = root). Walking new_parent's ancestor chain
//rejects new_parent == id and every descendant of id. An unchanged parent is a
//successful no-op that preserves sibling/root order; otherwise id is unlinked
//and appended to the end of the new parent's children (or roots_list).
bool Ctree_db::move_node(long long id, long long new_parent)
{
	std::map<long long, Node>::iterator it;
	std::map<long long, Node>::iterator new_parent_it = this->nodes.end();
	long long cur;
	size_t steps = 0;

	it = this->nodes.find(id);
	if (it == this->nodes.end()) return false;
	if (new_parent != 0)
	{
		new_parent_it = this->nodes.find(new_parent);
		if (new_parent_it == this->nodes.end()) return false;
	}
	cur = new_parent;
	while (cur != 0)
	{
		std::map<long long, Node>::const_iterator cit;

		if (cur == id) return false;
		cit = this->nodes.find(cur);
		if (cit == this->nodes.end()) return false;
		cur = cit->second.parent;
		++steps;
		if (steps > this->nodes.size()) return false;
	}
	if (it->second.parent == new_parent) return true;
	this->detach_from_parent(id);
	it->second.parent = new_parent;
	if (new_parent == 0)
		this->roots_list.push_back(id);
	else
		new_parent_it->second.children.push_back(id);
	return true;
}

long long Ctree_db::parent_of(long long id) const
{
	std::map<long long, Node>::const_iterator it = this->nodes.find(id);

	if (it == this->nodes.end()) return -1;
	return it->second.parent;
}

size_t Ctree_db::child_count(long long id) const
{
	std::map<long long, Node>::const_iterator it = this->nodes.find(id);

	if (it == this->nodes.end()) return 0;
	return it->second.children.size();
}

bool Ctree_db::children(long long id, std::vector<long long> &out) const
{
	std::map<long long, Node>::const_iterator it;

	out.clear();
	it = this->nodes.find(id);
	if (it == this->nodes.end()) return false;
	out = it->second.children;
	return true;
}

bool Ctree_db::roots(std::vector<long long> &out) const
{
	out.clear();
	out = this->roots_list;
	return true;
}

//Root-to-id path. The parent walk is bounded by the node count so a corrupt
//parent cycle cannot spin forever; any broken link clears out and fails.
bool Ctree_db::path(long long id, std::vector<long long> &out) const
{
	long long cur = id;
	size_t steps = 0;

	out.clear();
	if (this->nodes.find(id) == this->nodes.end()) return false;
	while (cur != 0)
	{
		std::map<long long, Node>::const_iterator it = this->nodes.find(cur);

		if (it == this->nodes.end())
		{
			out.clear();
			return false;
		}
		out.push_back(cur);
		cur = it->second.parent;
		++steps;
		if (steps > this->nodes.size())
		{
			out.clear();
			return false;
		}
	}
	std::reverse(out.begin(), out.end());
	return true;
}

//Iterative preorder subtree walk (children in stored order).
bool Ctree_db::subtree(long long id, std::vector<long long> &out) const
{
	std::vector<long long> stack;

	out.clear();
	if (this->nodes.find(id) == this->nodes.end()) return false;
	stack.push_back(id);
	while (!stack.empty())
	{
		long long cur = stack.back();
		std::map<long long, Node>::const_iterator it;
		const std::vector<long long> *children;

		stack.pop_back();
		it = this->nodes.find(cur);
		if (it == this->nodes.end())
		{
			out.clear();
			return false;
		}
		out.push_back(cur);
		if (out.size() > this->nodes.size())
		{
			out.clear();
			return false;
		}
		children = &it->second.children;
		for (size_t i = children->size(); i > 0; --i)
		{
			stack.push_back((*children)[i - 1]);
		}
		if (stack.size() > this->nodes.size())
		{
			out.clear();
			return false;
		}
	}
	return true;
}

int Ctree_db::depth(long long id) const
{
	std::map<long long, Node>::const_iterator it;
	long long cur;
	size_t steps = 0;

	if (this->nodes.find(id) == this->nodes.end()) return -1;
	cur = id;
	while (cur != 0)
	{
		it = this->nodes.find(cur);
		if (it == this->nodes.end()) return -1;
		cur = it->second.parent;
		++steps;
		if (steps > this->nodes.size()) return -1;
	}
	return (int)(steps - 1);
}

bool Ctree_db::is_ancestor(long long ancestor, long long node) const
{
	long long cur;
	size_t steps = 0;

	if (this->nodes.find(ancestor) == this->nodes.end()) return false;
	if (this->nodes.find(node) == this->nodes.end()) return false;
	if (ancestor == node) return true;
	cur = node;
	while (cur != 0)
	{
		std::map<long long, Node>::const_iterator it;

		if (cur == ancestor) return true;
		it = this->nodes.find(cur);
		if (it == this->nodes.end()) return false;
		cur = it->second.parent;
		++steps;
		if (steps > this->nodes.size()) return false;
	}
	return false;
}

//Ids are sorted even though a multimap keeps equal keys in insertion order:
//updates reinsert nodes, so insertion order is not id order.
size_t Ctree_db::find_label(const std::string &label, std::vector<long long> &out) const
{
	std::pair<std::multimap<std::string, long long>::const_iterator,
		std::multimap<std::string, long long>::const_iterator> range;

	out.clear();
	range = this->by_label.equal_range(label);
	for (std::multimap<std::string, long long>::const_iterator it = range.first;
		it != range.second; ++it)
	{
		out.push_back(it->second);
	}
	std::sort(out.begin(), out.end());
	return out.size();
}

size_t Ctree_db::find_value(long long value, std::vector<long long> &out) const
{
	std::pair<std::multimap<long long, long long>::const_iterator,
		std::multimap<long long, long long>::const_iterator> range;

	out.clear();
	range = this->by_value.equal_range(value);
	for (std::multimap<long long, long long>::const_iterator it = range.first;
		it != range.second; ++it)
	{
		out.push_back(it->second);
	}
	std::sort(out.begin(), out.end());
	return out.size();
}

//Full consistency check, iterative throughout:
//  - node ids match their map key, are positive and <= LLONG_MAX-1;
//  - next_id_value >= 1 and greater than every id; nodes/labels within limits;
//  - roots/children links are bidirectionally consistent, acyclic and cover
//    every node exactly once, and every node is reachable from roots_list;
//  - label/value indexes have exactly one correct entry per node.
bool Ctree_db::validate(std::string *err) const
{
	std::map<long long, Node>::const_iterator it;
	std::vector<long long> ids;
	std::vector<const Node *> nodes_by_id;
	std::vector<long long> occ;
	std::vector<long long> index_ids;
	std::vector<unsigned char> visited;
	std::vector<long long> stack;
	size_t i;
	size_t reached = 0;

	if (err != nullptr) err->clear();
	if (this->nodes.size() > db_max_nodes)
	{
		return db_fail(err, "too many nodes", 0);
	}
	if (this->next_id_value < 1)
	{
		return db_fail(err, "invalid next id", 0);
	}
	ids.reserve(this->nodes.size());
	nodes_by_id.reserve(this->nodes.size());
	for (it = this->nodes.begin(); it != this->nodes.end(); ++it)
	{
		const Node &node = it->second;

		if (node.id != it->first) return db_fail(err, "node id mismatch", 0);
		if (node.id <= 0 || node.id > LLONG_MAX - 1) return db_fail(err, "node id out of range", 0);
		if (node.label.size() > db_max_label) return db_fail(err, "label too large", 0);
		if (node.parent < 0 || node.parent == node.id || node.parent > LLONG_MAX - 1)
		{
			return db_fail(err, "invalid parent", 0);
		}
		if (node.id >= this->next_id_value) return db_fail(err, "next id not above max id", 0);
		ids.push_back(node.id);
		nodes_by_id.push_back(&node);
	}
	//Binary lookup on the sorted id vector + parallel node pointers: the same
	//existence/parent checks as map::find but cache-friendly (O13).
	//Every link must name an existing node with the matching parent field.
	//Collect all root/child occurrences, refusing to grow past the node count:
	//any extra occurrence means some node is linked twice or not at all.
	if (this->roots_list.size() > this->nodes.size())
	{
		return db_fail(err, "node link count mismatch", 0);
	}
	occ.reserve(ids.size());
	for (i = 0; i < this->roots_list.size(); ++i)
	{
		long long root_id = this->roots_list[i];
		std::vector<long long>::const_iterator rpos =
			std::lower_bound(ids.begin(), ids.end(), root_id);

		if (rpos == ids.end() || *rpos != root_id) return db_fail(err, "root not found", 0);
		if (nodes_by_id[(size_t)(rpos - ids.begin())]->parent != 0)
		{
			return db_fail(err, "root has parent", 0);
		}
		occ.push_back(root_id);
	}
	for (it = this->nodes.begin(); it != this->nodes.end(); ++it)
	{
		const std::vector<long long> &children = it->second.children;
		std::vector<long long>::const_iterator cit;

		if (children.size() > this->nodes.size() ||
			occ.size() > this->nodes.size() - children.size())
		{
			return db_fail(err, "node link count mismatch", 0);
		}
		for (cit = children.begin(); cit != children.end(); ++cit)
		{
			std::vector<long long>::const_iterator cpos =
				std::lower_bound(ids.begin(), ids.end(), *cit);

			if (cpos == ids.end() || *cpos != *cit) return db_fail(err, "child not found", 0);
			if (nodes_by_id[(size_t)(cpos - ids.begin())]->parent != it->first)
			{
				return db_fail(err, "child parent mismatch", 0);
			}
			occ.push_back(*cit);
		}
	}
	if (occ.size() != ids.size()) return db_fail(err, "node link count mismatch", 0);
	std::sort(occ.begin(), occ.end());
	for (i = 0; i < ids.size(); ++i)
	{
		if (occ[i] != ids[i])
		{
			return db_fail(err, "node linked more than once or not linked", 0);
		}
	}
	//Reachability and cycle check: walk from the roots; reaching any node twice
	//or leaving any node unvisited means a cycle or a disconnected component.
	visited.assign(ids.size(), 0);
	for (i = this->roots_list.size(); i > 0; --i)
	{
		stack.push_back(this->roots_list[i - 1]);
	}
	while (!stack.empty())
	{
		long long cur = stack.back();
		std::vector<long long>::const_iterator pos;
		size_t idx;
		const std::vector<long long> *children;

		stack.pop_back();
		pos = std::lower_bound(ids.begin(), ids.end(), cur);
		if (pos == ids.end() || *pos != cur) return db_fail(err, "unknown node on walk", 0);
		idx = (size_t)(pos - ids.begin());
		if (visited[idx] != 0) return db_fail(err, "cycle detected", 0);
		visited[idx] = 1;
		++reached;
		if (nodes_by_id[idx] == nullptr) return db_fail(err, "missing node on walk", 0);
		children = &nodes_by_id[idx]->children;
		for (i = children->size(); i > 0; --i)
		{
			stack.push_back((*children)[i - 1]);
		}
		if (stack.size() > this->nodes.size()) return db_fail(err, "cycle detected", 0);
	}
	if (reached != ids.size()) return db_fail(err, "unreachable node", 0);
	//Both secondary indexes must hold one correct entry per node.
	if (this->by_label.size() != this->nodes.size())
	{
		return db_fail(err, "label index size mismatch", 0);
	}
	index_ids.reserve(this->by_label.size());
	for (std::multimap<std::string, long long>::const_iterator lit = this->by_label.begin();
		lit != this->by_label.end(); ++lit)
	{
		std::vector<long long>::const_iterator lpos =
			std::lower_bound(ids.begin(), ids.end(), lit->second);

		if (lpos == ids.end() || *lpos != lit->second)
		{
			return db_fail(err, "label index unknown id", 0);
		}
		if (nodes_by_id[(size_t)(lpos - ids.begin())]->label != lit->first)
		{
			return db_fail(err, "label index key mismatch", 0);
		}
		index_ids.push_back(lit->second);
	}
	std::sort(index_ids.begin(), index_ids.end());
	for (i = 0; i < ids.size(); ++i)
	{
		if (index_ids[i] != ids[i]) return db_fail(err, "label index content mismatch", 0);
	}
	if (this->by_value.size() != this->nodes.size())
	{
		return db_fail(err, "value index size mismatch", 0);
	}
	index_ids.clear();
	for (std::multimap<long long, long long>::const_iterator vit = this->by_value.begin();
		vit != this->by_value.end(); ++vit)
	{
		std::vector<long long>::const_iterator vpos =
			std::lower_bound(ids.begin(), ids.end(), vit->second);

		if (vpos == ids.end() || *vpos != vit->second)
		{
			return db_fail(err, "value index unknown id", 0);
		}
		if (nodes_by_id[(size_t)(vpos - ids.begin())]->value != vit->first)
		{
			return db_fail(err, "value index key mismatch", 0);
		}
		index_ids.push_back(vit->second);
	}
	std::sort(index_ids.begin(), index_ids.end());
	for (i = 0; i < ids.size(); ++i)
	{
		if (index_ids[i] != ids[i]) return db_fail(err, "value index content mismatch", 0);
	}
	if (err != nullptr) err->clear();
	return true;
}

//Serialize the whole forest in preorder: tree-db/1, count <n>, then one node
//line per node with the stored parent and lowercase hex label. The store is
//validated first, so any internal inconsistency (bad links, index drift,
//limits, next_id) fails and clears out; the walk is iterative and safe on
//deep chains.
bool Ctree_db::serialize(std::string &out) const
{
	std::vector<long long> stack;
	size_t visited = 0;
	size_t i;

	out.clear();
	if (!this->validate(nullptr)) return false;
	for (std::map<long long, Node>::const_iterator pit = this->nodes.begin();
		pit != this->nodes.end(); ++pit)
	{
		if (!pit->second.payload.is_none()) return false;
	}
	out.reserve(this->nodes.size() * 32 + 32);//typical line ~29 bytes; labels may grow it
	out += db_format_name;
	out += "\ncount ";
	db_append_size(out, this->nodes.size());
	out.push_back('\n');
	for (i = this->roots_list.size(); i > 0; --i)
	{
		stack.push_back(this->roots_list[i - 1]);
	}
	while (!stack.empty())
	{
		long long cur = stack.back();
		std::map<long long, Node>::const_iterator it;
		const std::vector<long long> *children;

		stack.pop_back();
		it = this->nodes.find(cur);
		if (it == this->nodes.end())
		{
			out.clear();
			return false;
		}
		if (it->second.label.size() > db_max_label)
		{
			out.clear();
			return false;
		}
		out += "node ";
		db_append_ll(out, it->second.id);
		out.push_back(' ');
		db_append_ll(out, it->second.parent);
		out.push_back(' ');
		db_append_ll(out, it->second.value);
		out.push_back(' ');
		db_append_ll(out, (long long)it->second.type);
		out.push_back(' ');
		db_append_ll(out, (long long)it->second.property);
		out.push_back(' ');
		db_append_label(out, it->second.label);
		out.push_back('\n');
		++visited;
		if (visited > this->nodes.size())
		{
			out.clear();
			return false;
		}
		children = &it->second.children;
		for (i = children->size(); i > 0; --i)
		{
			stack.push_back((*children)[i - 1]);
		}
		if (stack.size() > this->nodes.size())
		{
			out.clear();
			return false;
		}
	}
	if (visited != this->nodes.size())
	{
		out.clear();
		return false;
	}
	return true;
}

//Parse a `tree-db/1` document into a temporary store; only a fully parsed and
//validated temporary store is assigned to *this, so failures leave the old
//state untouched. Lines are strict (no leading/trailing whitespace, "-" for an
//empty label, decimal fields, even hex otherwise), blank lines are ignored,
//CRLF is accepted, and every parent must appear before its children. Nodes are
//linked and indexed directly to keep the build linear-ish and to avoid any
//O(depth) operation; next_id_value is reconstructed as max id + 1.
bool Ctree_db::deserialize(const std::string &text, std::string *err, size_t max_nodes)
{
	enum Db_state
	{
		db_expect_header = 0,
		db_expect_count = 1,
		db_expect_nodes = 2,
	};
	Ctree_db tmp;
	std::string label;
	size_t pos = 0;
	size_t line_no = 0;
	size_t count = 0;
	size_t created = 0;
	size_t limit = (max_nodes < db_max_nodes) ? max_nodes : db_max_nodes;
	long long max_id = 0;
	int state = db_expect_header;

	if (err != nullptr) err->clear();
	while (pos < text.size())
	{
		size_t end = pos;
		size_t len;
		const char *line;
		size_t nfields;
		Db_field fields[db_node_fields];

		while (end < text.size() && text[end] != '\n') ++end;
		len = end - pos;
		if (len > 0 && text[pos + len - 1] == '\r') --len;
		line = text.data() + pos;
		pos = (end < text.size()) ? end + 1 : end;
		++line_no;
		if (len == 0) continue;
		//Only a trailing CR is ignored (CRLF). Space/tab are separators
		//between fields, so a line may neither start nor end with one; this
		//keeps the format strict and rejects whitespace-only filler lines.
		if (line[0] == ' ' || line[0] == '\t' || line[len - 1] == ' ' || line[len - 1] == '\t')
		{
			if (state == db_expect_header) return db_fail(err, "bad header", line_no);
			if (state == db_expect_count) return db_fail(err, "bad count", line_no);
			return db_fail(err, "bad node line", line_no);
		}
		if (state == db_expect_header)
		{
			if (len != sizeof(db_format_name) - 1 ||
				std::memcmp(line, db_format_name, len) != 0)
			{
				return db_fail(err, "bad header", line_no);
			}
			state = db_expect_count;
			continue;
		}
		if (state == db_expect_count)
		{
			nfields = db_split_fields(line, len, fields, 2);
			if (nfields != 2 || !db_field_equals(fields[0], "count") ||
				!db_parse_size(fields[1], count, limit))
			{
				return db_fail(err, "bad count", line_no);
			}
			state = db_expect_nodes;
			continue;
		}
		if (created >= count) return db_fail(err, "unexpected extra line", line_no);
		nfields = db_split_fields(line, len, fields, db_node_fields);
		if (nfields != db_node_fields || !db_field_equals(fields[0], "node"))
		{
			return db_fail(err, "bad node line", line_no);
		}
		{
			long long id;
			long long parent;
			long long value;
			long long type_value;
			long long property_value;
			std::map<long long, Node>::iterator parent_it = tmp.nodes.end();
			Node node;

			if (!db_parse_ll(fields[1], id) || id <= 0 || id > LLONG_MAX - 1)
			{
				return db_fail(err, "invalid id", line_no);
			}
			if (tmp.nodes.find(id) != tmp.nodes.end())
			{
				return db_fail(err, "duplicate id", line_no);
			}
			if (!db_parse_ll(fields[2], parent) || parent < 0)
			{
				return db_fail(err, "invalid parent", line_no);
			}
			if (parent != 0)
			{
				if (parent == id) return db_fail(err, "invalid parent", line_no);
				parent_it = tmp.nodes.find(parent);
				if (parent_it == tmp.nodes.end())
				{
					return db_fail(err, "parent not found", line_no);
				}
			}
			if (!db_parse_ll(fields[3], value))
			{
				return db_fail(err, "invalid value", line_no);
			}
			if (!db_parse_ll(fields[4], type_value) ||
				type_value < INT_MIN || type_value > INT_MAX)
			{
				return db_fail(err, "invalid type", line_no);
			}
			if (!db_parse_ll(fields[5], property_value) ||
				property_value < INT_MIN || property_value > INT_MAX)
			{
				return db_fail(err, "invalid property", line_no);
			}
			if (!db_parse_label(fields[6], label))
			{
				return db_fail(err, "invalid label", line_no);
			}
			//count was bounded by both max_nodes and the hard 1,000,000 cap.
			if (created + 1 > count || created + 1 > db_max_nodes)
			{
				return db_fail(err, "too many nodes", line_no);
			}
			node.id = id;
			node.parent = parent;
			node.value = value;
			node.type = (int)type_value;
			node.property = (int)property_value;
			node.label = label;
			{
				std::pair<std::map<long long, Node>::iterator, bool> ins =
					tmp.nodes.emplace(id, std::move(node));

				if (!ins.second) return db_fail(err, "duplicate id", line_no);
				if (parent == 0)
					tmp.roots_list.push_back(id);
				else
					parent_it->second.children.push_back(id);
				tmp.insert_indexes(id, ins.first->second);
			}
			if (id > max_id) max_id = id;
			++created;
		}
	}
	if (state == db_expect_header) return db_fail(err, "bad header", 0);
	if (state == db_expect_count) return db_fail(err, "bad count", 0);
	if (created != count) return db_fail(err, "missing nodes", line_no);
	tmp.next_id_value = tmp.nodes.empty() ? 1 : (max_id + 1);
	if (!tmp.validate(err)) return false;
	this->swap_state(tmp);
	if (err != nullptr) err->clear();
	return true;
}


//Serialize the whole forest as `tree-db/2` (same preorder/validation rules as
//v1 plus payload_tag/payload_text columns). Any unencodable payload (pointer,
//object, wstring, custom without to_text, oversized text) fails and clears out.
bool Ctree_db::serialize_v2(std::string &out) const
{
	std::vector<long long> stack;
	size_t visited = 0;
	size_t i;

	out.clear();
	if (!this->validate(nullptr)) return false;
	out.reserve(this->nodes.size() * 64 + 32);//v2 adds payload tag/text columns
	out += db_format_v2_name;
	out += "\ncount ";
	db_append_size(out, this->nodes.size());
	out.push_back('\n');
	for (i = this->roots_list.size(); i > 0; --i)
	{
		stack.push_back(this->roots_list[i - 1]);
	}
	while (!stack.empty())
	{
		long long cur = stack.back();
		std::map<long long, Node>::const_iterator it;
		const std::vector<long long> *children;
		std::string ptag;
		std::string ptext;
		std::string perr;

		stack.pop_back();
		it = this->nodes.find(cur);
		if (it == this->nodes.end())
		{
			out.clear();
			return false;
		}
		if (it->second.label.size() > db_max_label)
		{
			out.clear();
			return false;
		}
		if (!tree_payload_codec::encode(it->second.payload, ptag, ptext, &perr))
		{
			out.clear();
			return false;
		}
		if (ptag.empty() || ptext.empty() ||
			ptag.find(' ') != std::string::npos || ptext.find(' ') != std::string::npos ||
			ptag.find('\t') != std::string::npos || ptext.find('\t') != std::string::npos)
		{
			out.clear();
			return false;
		}
		out += "node ";
		db_append_ll(out, it->second.id);
		out.push_back(' ');
		db_append_ll(out, it->second.parent);
		out.push_back(' ');
		db_append_ll(out, it->second.value);
		out.push_back(' ');
		db_append_ll(out, (long long)it->second.type);
		out.push_back(' ');
		db_append_ll(out, (long long)it->second.property);
		out.push_back(' ');
		db_append_label(out, it->second.label);
		out.push_back(' ');
		out += ptag;
		out.push_back(' ');
		out += ptext;
		out.push_back('\n');
		++visited;
		if (visited > this->nodes.size())
		{
			out.clear();
			return false;
		}
		children = &it->second.children;
		for (i = children->size(); i > 0; --i)
		{
			stack.push_back((*children)[i - 1]);
		}
		if (stack.size() > this->nodes.size())
		{
			out.clear();
			return false;
		}
	}
	if (visited != this->nodes.size())
	{
		out.clear();
		return false;
	}
	return true;
}

//Parse a `tree-db/2` document atomically (same rules as v1 plus strict 9-field
//node lines and payload decode through tree_payload_codec/registry).
bool Ctree_db::deserialize_v2(const std::string &text, std::string *err,
	size_t max_nodes, const tree_payload_registry *registry)
{
	enum Db_state
	{
		db_expect_header = 0,
		db_expect_count = 1,
		db_expect_nodes = 2,
	};
	Ctree_db tmp;
	std::string label;
	size_t pos = 0;
	size_t line_no = 0;
	size_t count = 0;
	size_t created = 0;
	size_t limit = (max_nodes < db_max_nodes) ? max_nodes : db_max_nodes;
	long long max_id = 0;
	int state = db_expect_header;

	if (err != nullptr) err->clear();
	while (pos < text.size())
	{
		size_t end = pos;
		size_t len;
		const char *line;
		size_t nfields;
		Db_field fields[db_node_fields_v2];

		while (end < text.size() && text[end] != '\n') ++end;
		len = end - pos;
		if (len > 0 && text[pos + len - 1] == '\r') --len;
		line = text.data() + pos;
		pos = (end < text.size()) ? end + 1 : end;
		++line_no;
		if (len == 0) continue;
		if (line[0] == ' ' || line[0] == '\t' || line[len - 1] == ' ' || line[len - 1] == '\t')
		{
			if (state == db_expect_header) return db_fail(err, "bad header", line_no);
			if (state == db_expect_count) return db_fail(err, "bad count", line_no);
			return db_fail(err, "bad node line", line_no);
		}
		if (state == db_expect_header)
		{
			if (len != sizeof(db_format_v2_name) - 1 ||
				std::memcmp(line, db_format_v2_name, len) != 0)
			{
				return db_fail(err, "bad header", line_no);
			}
			state = db_expect_count;
			continue;
		}
		if (state == db_expect_count)
		{
			nfields = db_split_fields(line, len, fields, 2);
			if (nfields != 2 || !db_field_equals(fields[0], "count") ||
				!db_parse_size(fields[1], count, limit))
			{
				return db_fail(err, "bad count", line_no);
			}
			state = db_expect_nodes;
			continue;
		}
		if (created >= count) return db_fail(err, "unexpected extra line", line_no);
		nfields = db_split_fields(line, len, fields, db_node_fields_v2);
		if (nfields != db_node_fields_v2 || !db_field_equals(fields[0], "node"))
		{
			return db_fail(err, "bad node line", line_no);
		}
		{
			long long id;
			long long parent;
			long long value;
			long long type_value;
			long long property_value;
			std::map<long long, Node>::iterator parent_it = tmp.nodes.end();
			Node node;
			std::string ptag(fields[7].ptr, fields[7].len);
			std::string ptext(fields[8].ptr, fields[8].len);
			std::string perr;

			if (!db_parse_ll(fields[1], id) || id <= 0 || id > LLONG_MAX - 1)
			{
				return db_fail(err, "invalid id", line_no);
			}
			if (tmp.nodes.find(id) != tmp.nodes.end())
			{
				return db_fail(err, "duplicate id", line_no);
			}
			if (!db_parse_ll(fields[2], parent) || parent < 0)
			{
				return db_fail(err, "invalid parent", line_no);
			}
			if (parent != 0)
			{
				if (parent == id) return db_fail(err, "invalid parent", line_no);
				parent_it = tmp.nodes.find(parent);
				if (parent_it == tmp.nodes.end())
				{
					return db_fail(err, "parent not found", line_no);
				}
			}
			if (!db_parse_ll(fields[3], value))
			{
				return db_fail(err, "invalid value", line_no);
			}
			if (!db_parse_ll(fields[4], type_value) ||
				type_value < INT_MIN || type_value > INT_MAX)
			{
				return db_fail(err, "invalid type", line_no);
			}
			if (!db_parse_ll(fields[5], property_value) ||
				property_value < INT_MIN || property_value > INT_MAX)
			{
				return db_fail(err, "invalid property", line_no);
			}
			if (!db_parse_label(fields[6], label))
			{
				return db_fail(err, "invalid label", line_no);
			}
			if (created + 1 > count || created + 1 > db_max_nodes)
			{
				return db_fail(err, "too many nodes", line_no);
			}
			if (!tree_payload_codec::decode(ptag, ptext, node.payload, registry, &perr))
			{
				std::string reason = "invalid payload";

				if (!perr.empty())
				{
					reason += ": ";
					reason += perr;
				}
				return db_fail(err, reason.c_str(), line_no);
			}
			node.id = id;
			node.parent = parent;
			node.value = value;
			node.type = (int)type_value;
			node.property = (int)property_value;
			node.label = label;
			{
				std::pair<std::map<long long, Node>::iterator, bool> ins =
					tmp.nodes.emplace(id, std::move(node));

				if (!ins.second) return db_fail(err, "duplicate id", line_no);
				if (parent == 0)
					tmp.roots_list.push_back(id);
				else
					parent_it->second.children.push_back(id);
				tmp.insert_indexes(id, ins.first->second);
			}
			if (id > max_id) max_id = id;
			++created;
		}
	}
	if (state == db_expect_header) return db_fail(err, "bad header", 0);
	if (state == db_expect_count) return db_fail(err, "bad count", 0);
	if (created != count) return db_fail(err, "missing nodes", line_no);
	tmp.next_id_value = tmp.nodes.empty() ? 1 : (max_id + 1);
	if (!tmp.validate(err)) return false;
	this->swap_state(tmp);
	if (err != nullptr) err->clear();
	return true;
}

//First non-empty line (without trailing CR) for deserialize_auto.
static std::string db_peek_header(const std::string &text)
{
	size_t pos = 0;

	while (pos < text.size())
	{
		size_t end = pos;
		size_t len;

		while (end < text.size() && text[end] != '\n') ++end;
		len = end - pos;
		if (len > 0 && text[pos + len - 1] == '\r') --len;
		if (len != 0) return std::string(text.data() + pos, len);
		pos = (end < text.size()) ? end + 1 : end;
	}
	return std::string();
}

//Auto-detect tree-db/1 vs tree-db/2 by the first non-empty line; both paths
//are atomic so failures leave the current store untouched.
bool Ctree_db::deserialize_auto(const std::string &text, std::string *err,
	size_t max_nodes, const tree_payload_registry *registry)
{
	std::string header = db_peek_header(text);

	if (err != nullptr) err->clear();
	if (header == db_format_name) return this->deserialize(text, err, max_nodes);
	if (header == db_format_v2_name) return this->deserialize_v2(text, err, max_nodes, registry);
	if (err != nullptr) *err = "bad header";
	return false;
}

//Atomic save: serialize, write the complete text to <path>.tmp, flush, sync
//to disk, close (all results checked), then replace <path> with one rename.
//Any failure removes the temporary file and leaves the old target untouched.
bool Ctree_db::save_file(const std::string &path, std::string *err) const
{
	std::string text;
	std::string temp;
	std::FILE *fp;
	int attempt;
	int code;

	if (err != nullptr) err->clear();
	if (path.empty())
	{
		if (err != nullptr) *err = "empty path";
		return false;
	}
	{
		bool has_payload = false;
		std::map<long long, Node>::const_iterator pit;

		for (pit = this->nodes.begin(); pit != this->nodes.end(); ++pit)
		{
			if (!pit->second.payload.is_none())
			{
				has_payload = true;
				break;
			}
		}
		if (!(has_payload ? this->serialize_v2(text) : this->serialize(text)))
		{
			if (err != nullptr) *err = "serialize failed";
			return false;
		}
	}
	//Create a same-directory temp file exclusively (O_EXCL/CREATE_NEW), retry
	//with a fresh suffix on EEXIST; never follow a pre-existing symlink or
	//clobber a legacy "<path>.tmp" file.
	fp = nullptr;
	code = 0;
	for (attempt = 0; attempt < 128; ++attempt)
	{
		temp = db_temp_path(path, attempt);
		fp = db_open_exclusive_temp(temp, code);
		if (fp != nullptr) break;
		if (code != EEXIST)
		{
			return db_fail_errno(err, "can not open temp file", temp, code);
		}
	}
	if (fp == nullptr)
	{
		return db_fail_errno(err, "can not open temp file", temp, EEXIST);
	}
	if (!db_write_all(fp, text.data(), text.size()))
	{
		code = errno;
		std::fclose(fp);
		std::remove(temp.c_str());
		return db_fail_errno(err, "write failed", temp, code);
	}
	if (std::fflush(fp) != 0)
	{
		code = errno;
		std::fclose(fp);
		std::remove(temp.c_str());
		return db_fail_errno(err, "flush failed", temp, code);
	}
#if WINDOWS_OS
	if (_commit(_fileno(fp)) != 0)
	{
		code = errno;
		std::fclose(fp);
		std::remove(temp.c_str());
		return db_fail_errno(err, "sync failed", temp, code);
	}
#else
	if (fsync(fileno(fp)) != 0)
	{
		code = errno;
		std::fclose(fp);
		std::remove(temp.c_str());
		return db_fail_errno(err, "sync failed", temp, code);
	}
#endif
	if (std::fclose(fp) != 0)
	{
		code = errno;
		std::remove(temp.c_str());
		return db_fail_errno(err, "close failed", temp, code);
	}
#if WINDOWS_OS
	if (!MoveFileExA(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
	{
		unsigned long win_code = (unsigned long)GetLastError();

		std::remove(temp.c_str());
		return db_fail_win(err, "rename failed", path, win_code);
	}
#else
	if (std::rename(temp.c_str(), path.c_str()) != 0)
	{
		code = errno;
		std::remove(temp.c_str());
		return db_fail_errno(err, "rename failed", path, code);
	}
#endif
	return true;
}

//Read the whole file in 64 KiB chunks (cap 256 MiB), then deserialize
//atomically: on any open/read/close/parse error the old store is kept and *err
//receives a short reason. A successful load clears *err.
bool Ctree_db::load_file(const std::string &path, std::string *err,
	const tree_payload_registry *registry)
{
	std::string text;
	char buf[64 * 1024];
	std::FILE *fp;
	size_t n;
	int code;

	if (err != nullptr) err->clear();
	if (path.empty())
	{
		if (err != nullptr) *err = "empty path";
		return false;
	}
	fp = std::fopen(path.c_str(), "rb");
	if (fp == nullptr)
	{
		code = errno;
		return db_fail_errno(err, "can not open file", path, code);
	}
	while ((n = std::fread(buf, 1, sizeof(buf), fp)) > 0)
	{
		if (n > db_max_file_bytes - text.size())
		{
			std::fclose(fp);
			if (err != nullptr)
			{
				err->assign("file too large: ");
				err->append(path);
			}
			return false;
		}
		text.append(buf, n);
	}
	if (std::ferror(fp))
	{
		code = errno;
		std::fclose(fp);
		return db_fail_errno(err, "read failed", path, code);
	}
	if (std::fclose(fp) != 0)
	{
		code = errno;
		return db_fail_errno(err, "close failed", path, code);
	}
	return this->deserialize_auto(text, err, 1000000, registry);
}

#ifndef TREE_DB_TEST
#define TREE_DB_TEST 0//1
#endif

#if TREE_DB_TEST
#include <iostream>
int main()
{
	Ctree_db db;
	long long root = db.add_root(10, "root");
	long long child = db.add_child(root, 20, "child");
	std::string text;
	Ctree_db loaded;

	db.add_root(30, "second");
	db.set_value(child, 21);
	db.set_label(child, "child2");
	std::cout << "Ctree_db size=" << db.size() << " roots=" << db.root_count()
		<< " depth=" << db.depth(child) << " valid=" << db.validate() << std::endl;
	db.serialize(text);
	std::cout << text;
	if (loaded.deserialize(text)) std::cout << "round-trip size=" << loaded.size() << std::endl;
	return 0;
}
#endif
