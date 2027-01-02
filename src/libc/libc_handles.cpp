#include "libc_handles.h"

#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace n_libc {

ClibcHandles::ClibcHandles()
	: next_id(1)
{
}

ClibcHandles::~ClibcHandles()
{
	this->release_all();
}

const char *ClibcHandles::kind_name(int kind)
{
	switch (kind)
	{
	case libc_handle_file: return "file";
	case libc_handle_memory: return "memory";
	case libc_handle_none: return "none";
	default: return "unknown";
	}
}

//R11: entries are kept sorted by monotonic id (append-only, erase preserves
//order), so lookup is O(log n) instead of O(n).
ClibcHandles::Entry *ClibcHandles::find_entry(long long id)
{
	if (id <= 0) return nullptr;
	size_t lo = 0;
	size_t hi = this->entries.size();

	while (lo < hi)
	{
		size_t mid = lo + (hi - lo) / 2;

		if (this->entries[mid].id < id) lo = mid + 1;
		else hi = mid;
	}
	if (lo < this->entries.size() && this->entries[lo].id == id) return &this->entries[lo];
	return nullptr;
}

const ClibcHandles::Entry *ClibcHandles::find_entry(long long id) const
{
	if (id <= 0) return nullptr;
	size_t lo = 0;
	size_t hi = this->entries.size();

	while (lo < hi)
	{
		size_t mid = lo + (hi - lo) / 2;

		if (this->entries[mid].id < id) lo = mid + 1;
		else hi = mid;
	}
	if (lo < this->entries.size() && this->entries[lo].id == id) return &this->entries[lo];
	return nullptr;
}

long long ClibcHandles::add_file(FILE *f, const std::string &name, bool owned)
{
	Entry e;

	if (f == nullptr) return 0;
	if (this->next_id == LLONG_MAX)
	{
		errno = EOVERFLOW;
		return 0;
	}
	e.id = this->next_id++;
	e.kind = libc_handle_file;
	e.ptr = (void *)f;
	e.size = 0;
	e.owned = owned;
	e.closed = false;
	e.name = name;
	try
	{
		this->entries.push_back(e);
	}
	catch (...)
	{
		this->next_id--;
		throw;
	}
	return e.id;
}

long long ClibcHandles::add_memory(void *p, size_t size, bool owned, const std::string &name)
{
	Entry e;

	if (p == nullptr && size != 0) return 0;
	if (this->next_id == LLONG_MAX)
	{
		errno = EOVERFLOW;
		return 0;
	}
	e.id = this->next_id++;
	e.kind = libc_handle_memory;
	e.ptr = p;
	e.size = size;
	e.owned = owned;
	e.closed = false;
	e.name = name;
	try
	{
		this->entries.push_back(e);
	}
	catch (...)
	{
		this->next_id--;
		throw;
	}
	return e.id;
}

long long ClibcHandles::allocate_memory(size_t size)
{
	void *p;

	if (size == 0) size = 1;
	p = std::malloc(size);
	if (p == nullptr) return 0;
	return this->add_memory(p, size, true, "malloc");
}

void *ClibcHandles::lookup(long long id, int kind, size_t *size_out) const
{
	const Entry *e = this->find_entry(id);

	if (e == nullptr || e->closed) return nullptr;
	if (kind != libc_handle_none && e->kind != kind) return nullptr;
	if (size_out != nullptr) *size_out = e->size;
	return e->ptr;
}

bool ClibcHandles::valid(long long id, int kind) const
{
	const Entry *e = this->find_entry(id);

	if (e == nullptr || e->closed) return false;
	if (kind != libc_handle_none && e->kind != kind) return false;
	return true;
}

int ClibcHandles::kind_of(long long id) const
{
	const Entry *e = this->find_entry(id);

	return (e == nullptr || e->closed) ? libc_handle_none : e->kind;
}

size_t ClibcHandles::size_of(long long id) const
{
	const Entry *e = this->find_entry(id);

	return (e == nullptr || e->closed) ? 0 : e->size;
}

bool ClibcHandles::remove(long long id)
{
	for (size_t i = 0; i < this->entries.size(); ++i)
	{
		if (this->entries[i].id == id)
		{
			this->entries.erase(this->entries.begin() + (long)i);
			return true;
		}
	}
	return false;
}

long long ClibcHandles::replace_memory(long long id, void *ptr, size_t size)
{
	for (size_t i = 0; i < this->entries.size(); ++i)
	{
		if (this->entries[i].id != id) continue;
		if (this->entries[i].kind != libc_handle_memory || this->entries[i].closed) return 0;
		this->entries[i].ptr = ptr;
		this->entries[i].size = size;
		return id;
	}
	return 0;
}

int ClibcHandles::close(long long id, int *err_out)
{
	for (size_t i = 0; i < this->entries.size(); ++i)
	{
		Entry &e = this->entries[i];

		if (e.id != id) continue;
		if (e.closed)
		{
			if (err_out != nullptr) *err_out = EBADF;
			return -1;
		}
		int rc = 0;
		int saved_errno = 0;

		e.closed = true;
		if (e.owned)
		{
			if (e.kind == libc_handle_file)
			{
				rc = std::fclose((FILE *)e.ptr);
				saved_errno = errno;
			}
			else if (e.kind == libc_handle_memory)
			{
				std::free(e.ptr);
			}
		}
		e.ptr = nullptr;
		this->entries.erase(this->entries.begin() + (long)i);
		if (err_out != nullptr) *err_out = saved_errno;
		errno = saved_errno;
		return (rc == 0) ? 0 : -1;
	}
	if (err_out != nullptr) *err_out = EBADF;
	return -1;
}

int ClibcHandles::release_all()
{
	int count = 0;

	while (!this->entries.empty())
	{
		long long id = this->entries.back().id;

		if (this->close(id, nullptr) == 0) ++count;
		else if (!this->entries.empty() && this->entries.back().id == id)
		{
			//close() failed before removing (should not happen); drop defensively
			this->entries.pop_back();
		}
	}
	return count;
}

size_t ClibcHandles::open_count() const
{
	size_t n = 0;

	for (size_t i = 0; i < this->entries.size(); ++i)
	{
		if (!this->entries[i].closed) ++n;
	}
	return n;
}

std::string ClibcHandles::describe(bool json) const
{
	std::ostringstream os;

	if (json)
	{
		os << "[";
		for (size_t i = 0; i < this->entries.size(); ++i)
		{
			const Entry &e = this->entries[i];
			if (i != 0) os << ",";
			os << "{\"id\":" << e.id << ",\"kind\":\"" << kind_name(e.kind)
				<< "\",\"size\":" << e.size << ",\"owned\":" << (e.owned ? "true" : "false") << "}";
		}
		os << "]";
		return os.str();
	}
	for (size_t i = 0; i < this->entries.size(); ++i)
	{
		const Entry &e = this->entries[i];
		os << "handle id=" << e.id << " kind=" << kind_name(e.kind) << " size=" << e.size;
		if (!e.name.empty()) os << " name=" << e.name;
		os << "\n";
	}
	return os.str();
}

}
