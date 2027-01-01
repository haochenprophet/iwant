#ifndef LIBC_HANDLES_H
#define LIBC_HANDLES_H

#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace n_libc {

	enum LibcHandleKind
	{
		libc_handle_none = 0,
		libc_handle_file = 1,
		libc_handle_memory = 2
	};

	//Integer-handle table for C resources (FILE*, malloc blocks).  Handles are
	//monotonic and never reused, so a stale handle can never alias a new
	//resource.  The table closes/frees owned resources on destruction.
	class ClibcHandles
	{
	public:
		struct Entry
		{
			long long id;
			int kind;
			void *ptr;
			size_t size;
			bool owned;
			bool closed;
			std::string name;

			Entry() :id(0), kind(libc_handle_none), ptr(nullptr), size(0), owned(true), closed(false) {}
		};

		ClibcHandles();
		~ClibcHandles();
		ClibcHandles(const ClibcHandles &) = delete;
		ClibcHandles &operator = (const ClibcHandles &) = delete;

		long long add_file(FILE *f, const std::string &name = std::string(), bool owned = true);
		long long add_memory(void *p, size_t size, bool owned = true, const std::string &name = std::string());
		long long allocate_memory(size_t size);
		void *lookup(long long id, int kind, size_t *size_out = nullptr) const;
		bool valid(long long id, int kind = libc_handle_none) const;
		int kind_of(long long id) const;
		size_t size_of(long long id) const;
		int close(long long id, int *err_out = nullptr);
		bool remove(long long id);//detach without closing/freeing (caller owns cleanup)
		long long replace_memory(long long id, void *ptr, size_t size);
		int release_all();
		size_t size() const { return this->entries.size(); }
		size_t open_count() const;
		std::string describe(bool json = false) const;
		static const char *kind_name(int kind);

	private:
		Entry *find_entry(long long id);
		const Entry *find_entry(long long id) const;
		std::vector<Entry> entries;
		long long next_id;
	};

}

using namespace n_libc;

#endif
