#include "tree_payload.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>

namespace n_tree_payload {

	// ------------------------------------------------------------------
	// Small helpers
	// ------------------------------------------------------------------

	namespace {

		const char *const udata_names[] = {
			"none", "bool", "char", "uchar", "wchar", "short", "ushort", "int",
			"uint", "long", "ulong", "llong", "ullong", "float", "double",
			"voidp", "charp", "ucharp", "wcharp", "shortp", "ushortp", "intp",
			"uintp", "longp", "ulongp", "llongp", "ullongp", "floatp", "doublep",
			"string", "wstring", "buffer"
		};

		const size_t udata_name_count = sizeof(udata_names) / sizeof(udata_names[0]);

		bool valid_custom_tag(const char *tag)
		{
			size_t n = 0;

			if (tag == nullptr || tag[0] == '\0') return false;
			for (; tag[n] != '\0'; ++n)
			{
				char c = tag[n];

				if (n >= 64) return false;
				if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
					(c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-')
				{
					continue;
				}
				return false;
			}
			return n > 0;
		}

		int cmp_unsigned(unsigned long long a, unsigned long long b)
		{
			return (a < b) ? -1 : ((a > b) ? 1 : 0);
		}

		int cmp_signed(long long a, long long b)
		{
			return (a < b) ? -1 : ((a > b) ? 1 : 0);
		}

		bool double_is_nan(double d)
		{
			return d != d;
		}

		bool double_is_finite(double d)
		{
			return (d == d) && (d - d == 0.0);
		}

		// Compare a finite or infinite double against a signed 64-bit integer.
		// NaN sorts before every number; -0.0 and +0.0 equal zero.
		int cmp_double_signed(double d, long long i)
		{
			if (double_is_nan(d)) return -1;
			if (d < -9223372036854775808.0) return -1;
			if (d >= 9223372036854775808.0) return 1;
			{
				long long t = (long long)d;//truncates toward zero; d in [-2^63, 2^63)
				if (t < i) return -1;
				if (t > i) return 1;
				if (d > (double)t) return 1;
				if (d < (double)t) return -1;
				return 0;
			}
		}

		int cmp_double_unsigned(double d, unsigned long long u)
		{
			if (double_is_nan(d)) return -1;
			if (d < 0.0) return -1;
			if (d >= 18446744073709551616.0) return 1;
			{
				unsigned long long t = (unsigned long long)d;
				if (t < u) return -1;
				if (t > u) return 1;
				if (d > (double)t) return 1;
				if (d < (double)t) return -1;
				return 0;
			}
		}

		int cmp_double(double a, double b)
		{
			bool na = double_is_nan(a);
			bool nb = double_is_nan(b);

			if (na && nb) return 0;
			if (na) return -1;
			if (nb) return 1;
			return (a < b) ? -1 : ((a > b) ? 1 : 0);
		}

		enum NumClass
		{
			num_none = 0,
			num_signed,
			num_unsigned,
			num_real
		};

		struct NumView
		{
			NumClass cls;
			long long s;
			unsigned long long u;
			double d;
			NumView() : cls(num_none), s(0), u(0), d(0.0) {}
		};

		NumView udata_scalar_view(const Udata &u)
		{
			NumView n;

			switch (u.type)
			{
				case UdataType::bool_b:
					n.cls = num_signed;
					n.s = u.data.b ? 1 : 0;
					break;
				case UdataType::char_c:
					n.cls = num_signed;
					n.s = (long long)(signed char)u.data.c;
					break;
				case UdataType::wchart_wc:
					n.cls = num_signed;
					n.s = (long long)u.data.wc;
					break;
				case UdataType::short_s:
					n.cls = num_signed;
					n.s = (long long)u.data.s;
					break;
				case UdataType::int_i:
					n.cls = num_signed;
					n.s = (long long)u.data.i;
					break;
				case UdataType::long_l:
					n.cls = num_signed;
					n.s = (long long)u.data.l;
					break;
				case UdataType::long_long_ll:
					n.cls = num_signed;
					n.s = u.data.ll;
					break;
				case UdataType::unsigned_char_uc:
					n.cls = num_unsigned;
					n.u = (unsigned long long)u.data.uc;
					break;
				case UdataType::unsigned_short_us:
					n.cls = num_unsigned;
					n.u = (unsigned long long)u.data.us;
					break;
				case UdataType::unsigned_int_ui:
					n.cls = num_unsigned;
					n.u = (unsigned long long)u.data.ui;
					break;
				case UdataType::unsigned_long_ul:
					n.cls = num_unsigned;
					n.u = (unsigned long long)u.data.ul;
					break;
				case UdataType::unsigned_long_long_ull:
					n.cls = num_unsigned;
					n.u = u.data.ull;
					break;
				case UdataType::float_f:
					n.cls = num_real;
					n.d = (double)u.data.f;
					break;
				case UdataType::double_d:
					n.cls = num_real;
					n.d = u.data.d;
					break;
				default:
					break;
			}
			return n;
		}

		int cmp_num(const NumView &a, const NumView &b)
		{
			if (a.cls == num_signed && b.cls == num_signed) return cmp_signed(a.s, b.s);
			if (a.cls == num_unsigned && b.cls == num_unsigned) return cmp_unsigned(a.u, b.u);
			if (a.cls == num_signed && b.cls == num_unsigned)
			{
				if (a.s < 0) return -1;
				return cmp_unsigned((unsigned long long)a.s, b.u);
			}
			if (a.cls == num_unsigned && b.cls == num_signed)
			{
				if (b.s < 0) return 1;
				return cmp_unsigned(a.u, (unsigned long long)b.s);
			}
			if (a.cls == num_real && b.cls == num_real) return cmp_double(a.d, b.d);
			if (a.cls == num_real && b.cls == num_signed) return cmp_double_signed(a.d, b.s);
			if (a.cls == num_real && b.cls == num_unsigned) return cmp_double_unsigned(a.d, b.u);
			if (a.cls == num_signed && b.cls == num_real) return -cmp_double_signed(b.d, a.s);
			if (a.cls == num_unsigned && b.cls == num_real) return -cmp_double_unsigned(b.d, a.u);
			return 0;
		}

		const void *udata_typed_pointer(const Udata &u)
		{
			switch (u.type)
			{
				case UdataType::char_cp: return (const void *)u.data.cp;
				case UdataType::unsigned_char_ucp: return (const void *)u.data.ucp;
				case UdataType::wchart_wcp: return (const void *)u.data.wcp;
				case UdataType::short_sp: return (const void *)u.data.sp;
				case UdataType::unsigned_short_usp: return (const void *)u.data.usp;
				case UdataType::int_ip: return (const void *)u.data.ip;
				case UdataType::unsigned_int_uip: return (const void *)u.data.uip;
				case UdataType::long_lp: return (const void *)u.data.lp;
				case UdataType::unsigned_long_ulp: return (const void *)u.data.ulp;
				case UdataType::long_long_llp: return (const void *)u.data.llp;
				case UdataType::unsigned_long_long_ullp: return (const void *)u.data.ullp;
				case UdataType::float_fp: return (const void *)u.data.fp;
				case UdataType::double_dp: return (const void *)u.data.dp;
				default: return nullptr;
			}
		}

		unsigned long long pointer_bits(const void *p)
		{
			return (unsigned long long)(std::uintptr_t)p;
		}

		// Hash a byte range (FNV-1a seeded).
		unsigned long long fnv1a(const unsigned char *data, size_t size)
		{
			unsigned long long h = 14695981039346656037ULL;
			size_t i;

			for (i = 0; i < size; ++i)
			{
				h ^= (unsigned long long)data[i];
				h *= 1099511628211ULL;
			}
			return h;
		}

		unsigned long long hash_text(const char *text)
		{
			size_t n = (text == nullptr) ? 0 : std::strlen(text);

			return fnv1a((const unsigned char *)text, n);
		}

		unsigned long long hash_double_bits(double d);

		// Hash a numeric view in a canonical form that matches numeric equality:
		// integral values share one representation across bool/int/uint/real/Udata;
		// values outside the signed-64 range but inside uint64 use a second bucket;
		// other reals (fractional, inf, NaN, out of both ranges) use canonical bits.
		unsigned long long hash_num(const NumView &n)
		{
			unsigned long long h;

			if (n.cls == num_signed)
			{
				h = hash_text("num:i");
				return tree_payload::hash_combine(h, (unsigned long long)n.s);
			}
			if (n.cls == num_unsigned)
			{
				if (n.u <= (unsigned long long)std::numeric_limits<long long>::max())
				{
					h = hash_text("num:i");
					return tree_payload::hash_combine(h, n.u);
				}
				h = hash_text("num:u");
				return tree_payload::hash_combine(h, n.u);
			}
			if (n.cls == num_real)
			{
				double d = n.d;

				if (double_is_nan(d))
				{
					return tree_payload::hash_combine(hash_text("num:nan"), 0);
				}
				if (d >= -9223372036854775808.0 && d < 9223372036854775808.0)
				{
					long long t = (long long)d;
					if ((double)t == d)
					{
						h = hash_text("num:i");
						return tree_payload::hash_combine(h, (unsigned long long)t);
					}
				}
				else if (d >= 0.0 && d < 18446744073709551616.0)
				{
					unsigned long long t = (unsigned long long)d;
					if ((double)t == d)
					{
						h = hash_text("num:u");
						return tree_payload::hash_combine(h, t);
					}
				}
				return tree_payload::hash_combine(hash_text("num:r"), hash_double_bits(d));
			}
			return hash_text("num:none");
		}

		int cmp_bytes(const std::string &a, const std::string &b)
		{
			size_t n = (a.size() < b.size()) ? a.size() : b.size();
			size_t i;

			for (i = 0; i < n; ++i)
			{
				unsigned char ca = (unsigned char)a[i];
				unsigned char cb = (unsigned char)b[i];

				if (ca < cb) return -1;
				if (ca > cb) return 1;
			}
			if (a.size() < b.size()) return -1;
			if (a.size() > b.size()) return 1;
			return 0;
		}

		int cmp_wstring(const std::wstring &a, const std::wstring &b)
		{
			size_t n = (a.size() < b.size()) ? a.size() : b.size();
			size_t i;

			for (i = 0; i < n; ++i)
			{
				long long ca = (long long)a[i];
				long long cb = (long long)b[i];
				if (ca < cb) return -1;
				if (ca > cb) return 1;
			}
			if (a.size() < b.size()) return -1;
			if (a.size() > b.size()) return 1;
			return 0;
		}

		unsigned long long hash_wstring(const std::wstring &s)
		{
			unsigned long long h = hash_text("wstring");
			size_t i;

			for (i = 0; i < s.size(); ++i)
			{
				h = tree_payload::hash_combine(h, (unsigned long long)(long long)s[i]);
			}
			return h;
		}

		std::string hex_bytes(const std::string &s)
		{
			static const char digits[] = "0123456789abcdef";
			std::string out;
			size_t i;

			out.reserve(s.size() * 2);
			for (i = 0; i < s.size(); ++i)
			{
				unsigned char c = (unsigned char)s[i];
				out.push_back(digits[(c >> 4) & 0x0f]);
				out.push_back(digits[c & 0x0f]);
			}
			return out;
		}

		std::string format_pointer(const void *p)
		{
			char buf[32];
			int n = std::snprintf(buf, sizeof(buf), "0x%llx", (unsigned long long)(std::uintptr_t)p);
			return (n > 0) ? std::string(buf, (size_t)n) : std::string("0x0");
		}

		// Comparison helpers for Udata typed pointer arrays.
		template <typename T>
		typename std::enable_if<std::numeric_limits<T>::is_integer, int>::type
		cmp_elem_value(T a, T b)
		{
			return (a < b) ? -1 : ((a > b) ? 1 : 0);
		}

		template <typename T>
		typename std::enable_if<!std::numeric_limits<T>::is_integer, int>::type
		cmp_elem_value(T a, T b)
		{
			double da = (double)a;
			double db = (double)b;

			if (da != da && db != db) return 0;
			if (da != da) return -1;
			if (db != db) return 1;
			return (da < db) ? -1 : ((da > db) ? 1 : 0);
		}

		unsigned long long hash_double_bits(double d)
		{
			unsigned long long bits = 0;

			if (d != d) return 0x7ff8000000000000ULL;
			if (d == 0.0) d = 0.0;//normalize -0.0 to +0.0
			std::memcpy(&bits, &d, sizeof(d) <= sizeof(bits) ? sizeof(d) : sizeof(bits));
			return bits;
		}

		template <typename T>
		typename std::enable_if<std::numeric_limits<T>::is_integer, unsigned long long>::type
		hash_elem_value(T value)
		{
			return tree_payload::hash_combine(hash_text("num:i"), (unsigned long long)value);
		}

		template <typename T>
		typename std::enable_if<!std::numeric_limits<T>::is_integer, unsigned long long>::type
		hash_elem_value(T value)
		{
			return hash_double_bits((double)value);
		}

		template <typename T>
		int cmp_elem_array(const T *a, size_t alen, const T *b, size_t blen)
		{
			size_t n = (alen < blen) ? alen : blen;
			size_t i;

			for (i = 0; i < n; ++i)
			{
				int c = cmp_elem_value<T>(a[i], b[i]);

				if (c != 0) return c;
			}
			if (alen < blen) return -1;
			if (alen > blen) return 1;
			return 0;
		}

		template <typename T>
		unsigned long long hash_elem_array(const T *a, size_t len, const char *tag)
		{
			unsigned long long h = tree_payload::hash_combine(hash_text(tag), (unsigned long long)len);
			size_t i;

			for (i = 0; i < len; ++i)
			{
				h = tree_payload::hash_combine(h, hash_elem_value<T>(a[i]));
			}
			return h;
		}

		int cmp_typed_pointer(const Udata &a, const Udata &b)
		{
			const void *pa = udata_typed_pointer(a);
			const void *pb = udata_typed_pointer(b);

			if (a.type != b.type)
			{
				// Same family, different element types: order by stable type name.
				return std::strcmp(udata_type_name(a.type), udata_type_name(b.type));
			}
			if (pa == nullptr && pb == nullptr) return cmp_unsigned((unsigned long long)a.len, (unsigned long long)b.len);
			if (pa == nullptr) return -1;
			if (pb == nullptr) return 1;
			switch (a.type)
			{
				case UdataType::char_cp:
					return cmp_elem_array<unsigned char>((const unsigned char *)pa, a.len, (const unsigned char *)pb, b.len);
				case UdataType::unsigned_char_ucp:
					return cmp_elem_array<unsigned char>((const unsigned char *)pa, a.len, (const unsigned char *)pb, b.len);
				case UdataType::wchart_wcp:
					return cmp_elem_array<wchar_t>((const wchar_t *)pa, a.len, (const wchar_t *)pb, b.len);
				case UdataType::short_sp:
					return cmp_elem_array<short>((const short *)pa, a.len, (const short *)pb, b.len);
				case UdataType::unsigned_short_usp:
					return cmp_elem_array<unsigned short>((const unsigned short *)pa, a.len, (const unsigned short *)pb, b.len);
				case UdataType::int_ip:
					return cmp_elem_array<int>((const int *)pa, a.len, (const int *)pb, b.len);
				case UdataType::unsigned_int_uip:
					return cmp_elem_array<unsigned int>((const unsigned int *)pa, a.len, (const unsigned int *)pb, b.len);
				case UdataType::long_lp:
					return cmp_elem_array<long>((const long *)pa, a.len, (const long *)pb, b.len);
				case UdataType::unsigned_long_ulp:
					return cmp_elem_array<unsigned long>((const unsigned long *)pa, a.len, (const unsigned long *)pb, b.len);
				case UdataType::long_long_llp:
					return cmp_elem_array<long long>((const long long *)pa, a.len, (const long long *)pb, b.len);
				case UdataType::unsigned_long_long_ullp:
					return cmp_elem_array<unsigned long long>((const unsigned long long *)pa, a.len, (const unsigned long long *)pb, b.len);
				case UdataType::float_fp:
					return cmp_elem_array<float>((const float *)pa, a.len, (const float *)pb, b.len);
				case UdataType::double_dp:
					return cmp_elem_array<double>((const double *)pa, a.len, (const double *)pb, b.len);
				default:
					return 0;
			}
		}

		unsigned long long hash_typed_pointer(const Udata &u)
		{
			const void *p = udata_typed_pointer(u);
			unsigned long long h = tree_payload::hash_combine(hash_text("udata.ptrarray"), hash_text(udata_type_name(u.type)));

			h = tree_payload::hash_combine(h, (unsigned long long)u.len);
			if (p == nullptr)
			{
				return tree_payload::hash_combine(h, 0x6e756c6cULL);
			}
			switch (u.type)
			{
				case UdataType::char_cp:
					return tree_payload::hash_combine(h, fnv1a((const unsigned char *)p, u.len));
				case UdataType::unsigned_char_ucp:
					return tree_payload::hash_combine(h, fnv1a((const unsigned char *)p, u.len));
				case UdataType::wchart_wcp:
					return tree_payload::hash_combine(h, hash_elem_array<wchar_t>((const wchar_t *)p, u.len, "wchar"));
				case UdataType::short_sp:
					return tree_payload::hash_combine(h, hash_elem_array<short>((const short *)p, u.len, "short"));
				case UdataType::unsigned_short_usp:
					return tree_payload::hash_combine(h, hash_elem_array<unsigned short>((const unsigned short *)p, u.len, "ushort"));
				case UdataType::int_ip:
					return tree_payload::hash_combine(h, hash_elem_array<int>((const int *)p, u.len, "int"));
				case UdataType::unsigned_int_uip:
					return tree_payload::hash_combine(h, hash_elem_array<unsigned int>((const unsigned int *)p, u.len, "uint"));
				case UdataType::long_lp:
					return tree_payload::hash_combine(h, hash_elem_array<long>((const long *)p, u.len, "long"));
				case UdataType::unsigned_long_ulp:
					return tree_payload::hash_combine(h, hash_elem_array<unsigned long>((const unsigned long *)p, u.len, "ulong"));
				case UdataType::long_long_llp:
					return tree_payload::hash_combine(h, hash_elem_array<long long>((const long long *)p, u.len, "llong"));
				case UdataType::unsigned_long_long_ullp:
					return tree_payload::hash_combine(h, hash_elem_array<unsigned long long>((const unsigned long long *)p, u.len, "ullong"));
				case UdataType::float_fp:
					return tree_payload::hash_combine(h, hash_elem_array<float>((const float *)p, u.len, "float"));
				case UdataType::double_dp:
					return tree_payload::hash_combine(h, hash_elem_array<double>((const double *)p, u.len, "double"));
				default:
					return h;
			}
		}

	} // namespace

	// ------------------------------------------------------------------
	// Udata type names / registry
	// ------------------------------------------------------------------

	const char *udata_type_name(UdataType type)
	{
		int idx = (int)type;

		if (idx < 0 || (size_t)idx >= udata_name_count) return "invalid";
		return udata_names[(size_t)idx];
	}

	bool udata_type_valid(UdataType type)
	{
		int idx = (int)type;

		return idx >= 0 && (size_t)idx < udata_name_count;
	}

	bool udata_type_from_name(const char *name, UdataType &out)
	{
		size_t i;

		if (name == nullptr) return false;
		for (i = 0; i < udata_name_count; ++i)
		{
			if (std::strcmp(name, udata_names[i]) == 0)
			{
				out = (UdataType)i;
				return true;
			}
		}
		return false;
	}

	size_t udata_type_count()
	{
		return udata_name_count;
	}

	UdataType udata_type_at(size_t index)
	{
		if (index >= udata_name_count) return UdataType::none;
		return (UdataType)index;
	}

	bool udata_type_is_numeric(UdataType type)
	{
		switch (type)
		{
			case UdataType::bool_b:
			case UdataType::char_c:
			case UdataType::unsigned_char_uc:
			case UdataType::wchart_wc:
			case UdataType::short_s:
			case UdataType::unsigned_short_us:
			case UdataType::int_i:
			case UdataType::unsigned_int_ui:
			case UdataType::long_l:
			case UdataType::unsigned_long_ul:
			case UdataType::long_long_ll:
			case UdataType::unsigned_long_long_ull:
			case UdataType::float_f:
			case UdataType::double_d:
				return true;
			default:
				return false;
		}
	}

	bool udata_type_is_typed_pointer(UdataType type)
	{
		switch (type)
		{
			case UdataType::char_cp:
			case UdataType::unsigned_char_ucp:
			case UdataType::wchart_wcp:
			case UdataType::short_sp:
			case UdataType::unsigned_short_usp:
			case UdataType::int_ip:
			case UdataType::unsigned_int_uip:
			case UdataType::long_lp:
			case UdataType::unsigned_long_ulp:
			case UdataType::long_long_llp:
			case UdataType::unsigned_long_long_ullp:
			case UdataType::float_fp:
			case UdataType::double_dp:
				return true;
			default:
				return false;
		}
	}

	bool udata_type_is_codec_serializable(UdataType type)
	{
		return udata_type_is_numeric(type) || type == UdataType::std_string_ss ||
			type == UdataType::buffer;
	}

	bool tree_payload_registry::add(const tree_payload_ops *ops)
	{
		size_t i;

		if (ops == nullptr || !valid_custom_tag(ops->tag)) return false;
		for (i = 0; i < this->entries.size(); ++i)
		{
			if (std::strcmp(this->entries[i]->tag, ops->tag) == 0) return false;
		}
		this->entries.push_back(ops);
		return true;
	}

	const tree_payload_ops *tree_payload_registry::find(const char *tag) const
	{
		size_t i;

		if (tag == nullptr) return nullptr;
		for (i = 0; i < this->entries.size(); ++i)
		{
			if (std::strcmp(this->entries[i]->tag, tag) == 0) return this->entries[i];
		}
		return nullptr;
	}

	// ------------------------------------------------------------------
	// tree_payload lifecycle
	// ------------------------------------------------------------------

	tree_payload::tree_payload()
		: kind_value(TreePayloadKind::none),
		int_value_data(0),
		uint_value_data(0),
		real_value_data(0.0),
		bool_value_data(false),
		udata_null_value(false),
		pointer_value(nullptr),
		size_value(0),
		ops_value(nullptr),
		owned_value(false)
	{
	}

	tree_payload::tree_payload(const tree_payload &other)
		: kind_value(TreePayloadKind::none),
		int_value_data(0),
		uint_value_data(0),
		real_value_data(0.0),
		bool_value_data(false),
		udata_null_value(false),
		pointer_value(nullptr),
		size_value(0),
		ops_value(nullptr),
		owned_value(false)
	{
		this->copy_from_impl(other);
	}

	tree_payload::tree_payload(tree_payload &&other) noexcept
		: kind_value(TreePayloadKind::none),
		int_value_data(0),
		uint_value_data(0),
		real_value_data(0.0),
		bool_value_data(false),
		udata_null_value(false),
		pointer_value(nullptr),
		size_value(0),
		ops_value(nullptr),
		owned_value(false)
	{
		this->swap_impl(other);
		other.reset();
		this->fix_udata_view();
	}

	tree_payload::~tree_payload()
	{
		this->reset();
	}

	tree_payload &tree_payload::operator = (const tree_payload &other)
	{
		if (this != &other)
		{
			tree_payload tmp(other);
			this->swap(tmp);
			this->fix_udata_view();
		}
		return *this;
	}

	tree_payload &tree_payload::operator = (tree_payload &&other) noexcept
	{
		if (this != &other)
		{
			tree_payload tmp(std::move(other));
			this->swap(tmp);
			this->fix_udata_view();
		}
		return *this;
	}

	void tree_payload::swap(tree_payload &other) noexcept
	{
		this->swap_impl(other);
		this->fix_udata_view();
		other.fix_udata_view();
	}

	void tree_payload::swap_impl(tree_payload &other) noexcept
	{
		std::swap(this->kind_value, other.kind_value);
		std::swap(this->udata_value, other.udata_value);
		std::swap(this->int_value_data, other.int_value_data);
		std::swap(this->uint_value_data, other.uint_value_data);
		std::swap(this->real_value_data, other.real_value_data);
		std::swap(this->bool_value_data, other.bool_value_data);
		std::swap(this->udata_null_value, other.udata_null_value);
		std::swap(this->string_value_data, other.string_value_data);
		std::swap(this->wstring_value_data, other.wstring_value_data);
		std::swap(this->pointer_value, other.pointer_value);
		std::swap(this->object_owner, other.object_owner);
		std::swap(this->size_value, other.size_value);
		std::swap(this->ops_value, other.ops_value);
		std::swap(this->owned_value, other.owned_value);
	}

	void tree_payload::reset()
	{
		if (this->kind_value == TreePayloadKind::custom && this->owned_value &&
			this->ops_value != nullptr && this->ops_value->destroy != nullptr &&
			this->pointer_value != nullptr)
		{
			this->ops_value->destroy(this->pointer_value, this->size_value);
		}
		this->object_owner.reset();
		this->kind_value = TreePayloadKind::none;
		this->udata_value = Udata();
		this->int_value_data = 0;
		this->uint_value_data = 0;
		this->real_value_data = 0.0;
		this->bool_value_data = false;
		this->udata_null_value = false;
		this->string_value_data.clear();
		this->wstring_value_data.clear();
		this->pointer_value = nullptr;
		this->size_value = 0;
		this->ops_value = nullptr;
		this->owned_value = false;
	}

	void tree_payload::clear()
	{
		this->reset();
	}

	void tree_payload::fix_udata_view()
	{
		static char empty_buffer_anchor = 0;

		if (this->kind_value != TreePayloadKind::udata) return;
		switch (this->udata_value.type)
		{
			case UdataType::std_string_ss:
				this->udata_value.data.ss = this->udata_null_value ? nullptr : &this->string_value_data;
				break;
			case UdataType::std_wstring_sws:
				this->udata_value.data.sws = this->udata_null_value ? nullptr : &this->wstring_value_data;
				break;
			case UdataType::buffer:
				if (this->udata_null_value)
				{
					this->udata_value.data.buffer.start = nullptr;
					this->udata_value.data.buffer.end = nullptr;
				}
				else
				{
					char *base = this->string_value_data.empty() ? &empty_buffer_anchor : &this->string_value_data[0];
					this->udata_value.data.buffer.start = base;
					this->udata_value.data.buffer.end = base + this->string_value_data.size();
				}
				break;
			default:
				break;
		}
	}

	void tree_payload::copy_from_impl(const tree_payload &other)
	{
		if (&other == this) return;
		this->reset();
		if (other.kind_value == TreePayloadKind::custom)
		{
			if (other.owned_value)
			{
				if (other.ops_value == nullptr || other.ops_value->clone == nullptr ||
					other.ops_value->destroy == nullptr)
				{
					return;//invalid owned custom copy -> empty
				}
				{
					void *copy = other.ops_value->clone(other.pointer_value, other.size_value);
					if (copy == nullptr) return;//clone failure -> empty
					this->kind_value = TreePayloadKind::custom;
					this->pointer_value = copy;
					this->size_value = other.size_value;
					this->ops_value = other.ops_value;
					this->owned_value = true;
				}
			}
			else
			{
				this->kind_value = TreePayloadKind::custom;
				this->pointer_value = other.pointer_value;
				this->size_value = other.size_value;
				this->ops_value = other.ops_value;
				this->owned_value = false;
			}
			return;
		}
		if (other.kind_value == TreePayloadKind::object)
		{
			this->kind_value = TreePayloadKind::object;
			this->pointer_value = other.pointer_value;
			this->object_owner = other.object_owner;
			this->owned_value = other.owned_value && other.object_owner != nullptr;
			return;
		}
		this->kind_value = other.kind_value;
		this->udata_value = other.udata_value;
		this->udata_null_value = other.udata_null_value;
		this->int_value_data = other.int_value_data;
		this->uint_value_data = other.uint_value_data;
		this->real_value_data = other.real_value_data;
		this->bool_value_data = other.bool_value_data;
		this->string_value_data = other.string_value_data;
		this->wstring_value_data = other.wstring_value_data;
		this->pointer_value = other.pointer_value;
		this->size_value = other.size_value;
		this->ops_value = other.ops_value;
		this->owned_value = other.owned_value;
		this->fix_udata_view();
	}

	// ------------------------------------------------------------------
	// Factories
	// ------------------------------------------------------------------

	tree_payload tree_payload::make_none()
	{
		return tree_payload();
	}

	tree_payload tree_payload::make_bool(bool value)
	{
		tree_payload p;

		p.kind_value = TreePayloadKind::boolean;
		p.bool_value_data = value;
		return p;
	}

	tree_payload tree_payload::make_int(long long value)
	{
		tree_payload p;

		p.kind_value = TreePayloadKind::integer;
		p.int_value_data = value;
		return p;
	}

	tree_payload tree_payload::make_uint(unsigned long long value)
	{
		tree_payload p;

		p.kind_value = TreePayloadKind::unsigned_integer;
		p.uint_value_data = value;
		return p;
	}

	tree_payload tree_payload::make_real(double value)
	{
		tree_payload p;

		p.kind_value = TreePayloadKind::real;
		p.real_value_data = value;
		return p;
	}

	tree_payload tree_payload::make_string(const std::string &value)
	{
		tree_payload p;

		p.kind_value = TreePayloadKind::string;
		p.string_value_data = value;
		return p;
	}

	tree_payload tree_payload::make_string(const char *value)
	{
		return tree_payload::make_string(value == nullptr ? std::string() : std::string(value));
	}

	tree_payload tree_payload::make_wstring(const std::wstring &value)
	{
		tree_payload p;

		p.kind_value = TreePayloadKind::wstring;
		p.wstring_value_data = value;
		return p;
	}

	tree_payload tree_payload::make_bytes(const void *data, size_t size)
	{
		tree_payload p;

		if (data == nullptr && size != 0) return p;
		p.kind_value = TreePayloadKind::bytes;
		if (size != 0) p.string_value_data.assign((const char *)data, size);
		return p;
	}

	tree_payload tree_payload::make_bytes(const std::string &value)
	{
		tree_payload p;

		p.kind_value = TreePayloadKind::bytes;
		p.string_value_data = value;
		return p;
	}

	tree_payload tree_payload::make_pointer(void *pointer)
	{
		tree_payload p;

		p.kind_value = TreePayloadKind::pointer;
		p.pointer_value = pointer;
		return p;
	}

	tree_payload tree_payload::make_object(Object *object)
	{
		return tree_payload::make_object(object, false);
	}

	tree_payload tree_payload::make_owned_object(Object *object)
	{
		return tree_payload::make_object(object, true);
	}

	tree_payload tree_payload::make_object(Object *object, bool owned)
	{
		tree_payload p;

		p.kind_value = TreePayloadKind::object;
		p.pointer_value = (void *)object;
		if (owned && object != nullptr)
		{
			p.owned_value = true;
			p.object_owner = std::shared_ptr<Object>(object, [](Object *o) { delete o; });
		}
		return p;
	}

	tree_payload tree_payload::make_custom(void *data, size_t size,
		const tree_payload_ops *ops, bool owned, bool *ok)
	{
		tree_payload p;

		if (ok != nullptr) *ok = false;
		if (ops == nullptr || !valid_custom_tag(ops->tag)) return p;
		if (owned && (ops->clone == nullptr || ops->destroy == nullptr)) return p;
		p.kind_value = TreePayloadKind::custom;
		p.pointer_value = data;
		p.size_value = size;
		p.ops_value = ops;
		p.owned_value = owned;
		if (ok != nullptr) *ok = true;
		return p;
	}

	tree_payload tree_payload::make_udata(const Udata &value)
	{
		tree_payload p;

		if (!udata_type_valid(value.type)) return p;
		if (value.type == UdataType::none) return p;
		p.kind_value = TreePayloadKind::udata;
		p.udata_value = value;
		p.udata_null_value = false;
		switch (value.type)
		{
			case UdataType::std_string_ss:
				if (value.data.ss == nullptr)
				{
					p.udata_null_value = true;
				}
				else
				{
					p.string_value_data = *value.data.ss;
				}
				break;
			case UdataType::std_wstring_sws:
				if (value.data.sws == nullptr)
				{
					p.udata_null_value = true;
				}
				else
				{
					p.wstring_value_data = *value.data.sws;
				}
				break;
			case UdataType::buffer:
				if (value.data.buffer.start == nullptr && value.data.buffer.end == nullptr)
				{
					p.udata_null_value = true;
				}
				else if (value.data.buffer.start != nullptr && value.data.buffer.end != nullptr &&
					value.data.buffer.end >= value.data.buffer.start)
				{
					const char *start = (const char *)value.data.buffer.start;
					size_t len = (size_t)((const char *)value.data.buffer.end - start);
					p.string_value_data.assign(start, len);
				}
				else
				{
					//Malformed range: treat as null buffer; never dereference.
					p.udata_null_value = true;
				}
				break;
			case UdataType::void_p:
				p.udata_null_value = (value.data.p == nullptr);
				break;
			default:
				if (udata_type_is_typed_pointer(value.type))
				{
					p.udata_null_value = (udata_typed_pointer(value) == nullptr);
				}
				break;
		}
		p.fix_udata_view();
		return p;
	}

	// ------------------------------------------------------------------
	// State / accessors
	// ------------------------------------------------------------------

	bool tree_payload::is_numeric() const
	{
		switch (this->kind_value)
		{
			case TreePayloadKind::boolean:
			case TreePayloadKind::integer:
			case TreePayloadKind::unsigned_integer:
			case TreePayloadKind::real:
				return true;
			case TreePayloadKind::udata:
				return udata_type_is_numeric(this->udata_value.type);
			default:
				return false;
		}
	}

	const Udata *tree_payload::udata_view() const
	{
		return (this->kind_value == TreePayloadKind::udata) ? &this->udata_value : nullptr;
	}

	void *tree_payload::pointer() const
	{
		return (this->kind_value == TreePayloadKind::pointer) ? this->pointer_value : nullptr;
	}

	Object *tree_payload::object() const
	{
		return (this->kind_value == TreePayloadKind::object) ? (Object *)this->pointer_value : nullptr;
	}

	void *tree_payload::address() const
	{
		switch (this->kind_value)
		{
			case TreePayloadKind::pointer:
			case TreePayloadKind::object:
			case TreePayloadKind::custom:
				return this->pointer_value;
			case TreePayloadKind::string:
			case TreePayloadKind::bytes:
				return const_cast<char *>(this->string_value_data.data());
			case TreePayloadKind::wstring:
				return const_cast<wchar_t *>(this->wstring_value_data.data());
			case TreePayloadKind::udata:
				if (this->udata_null_value) return nullptr;
				switch (this->udata_value.type)
				{
					case UdataType::void_p: return this->udata_value.data.p;
					case UdataType::char_cp: return this->udata_value.data.cp;
					case UdataType::unsigned_char_ucp: return this->udata_value.data.ucp;
					case UdataType::wchart_wcp: return this->udata_value.data.wcp;
					case UdataType::short_sp: return this->udata_value.data.sp;
					case UdataType::unsigned_short_usp: return this->udata_value.data.usp;
					case UdataType::int_ip: return this->udata_value.data.ip;
					case UdataType::unsigned_int_uip: return this->udata_value.data.uip;
					case UdataType::long_lp: return this->udata_value.data.lp;
					case UdataType::unsigned_long_ulp: return this->udata_value.data.ulp;
					case UdataType::long_long_llp: return this->udata_value.data.llp;
					case UdataType::unsigned_long_long_ullp: return this->udata_value.data.ullp;
					case UdataType::float_fp: return this->udata_value.data.fp;
					case UdataType::double_dp: return this->udata_value.data.dp;
					case UdataType::std_string_ss: return this->udata_value.data.ss;
					case UdataType::std_wstring_sws: return this->udata_value.data.sws;
					case UdataType::buffer: return this->udata_value.data.buffer.start;
					default: return nullptr;
				}
			default:
				return nullptr;
		}
	}

	const void *tree_payload::custom_data() const
	{
		return (this->kind_value == TreePayloadKind::custom) ? this->pointer_value : nullptr;
	}

	size_t tree_payload::custom_size() const
	{
		return (this->kind_value == TreePayloadKind::custom) ? this->size_value : 0;
	}

	const std::string &tree_payload::string_value() const
	{
		return this->string_value_data;
	}

	const std::wstring &tree_payload::wstring_value() const
	{
		return this->wstring_value_data;
	}

	const std::string &tree_payload::bytes_value() const
	{
		return this->string_value_data;
	}

	bool tree_payload::bool_value() const
	{
		return (this->kind_value == TreePayloadKind::boolean) ? this->bool_value_data : false;
	}

	long long tree_payload::int_value() const
	{
		return (this->kind_value == TreePayloadKind::integer) ? this->int_value_data : 0;
	}

	unsigned long long tree_payload::uint_value() const
	{
		return (this->kind_value == TreePayloadKind::unsigned_integer) ? this->uint_value_data : 0;
	}

	double tree_payload::real_value() const
	{
		return (this->kind_value == TreePayloadKind::real) ? this->real_value_data : 0.0;
	}

	bool tree_payload::get_udata(Udata &out) const
	{
		out = Udata();
		switch (this->kind_value)
		{
			case TreePayloadKind::none:
				return true;
			case TreePayloadKind::boolean:
				out.type = UdataType::bool_b;
				out.data.b = this->bool_value_data;
				out.len = 1;
				return true;
			case TreePayloadKind::integer:
				out.type = UdataType::long_long_ll;
				out.data.ll = this->int_value_data;
				out.len = 1;
				return true;
			case TreePayloadKind::unsigned_integer:
				out.type = UdataType::unsigned_long_long_ull;
				out.data.ull = this->uint_value_data;
				out.len = 1;
				return true;
			case TreePayloadKind::real:
				out.type = UdataType::double_d;
				out.data.d = this->real_value_data;
				out.len = 1;
				return true;
			case TreePayloadKind::string:
				out.type = UdataType::std_string_ss;
				out.data.ss = const_cast<std::string *>(&this->string_value_data);
				out.len = 1;
				return true;
			case TreePayloadKind::wstring:
				out.type = UdataType::std_wstring_sws;
				out.data.sws = const_cast<std::wstring *>(&this->wstring_value_data);
				out.len = 1;
				return true;
			case TreePayloadKind::bytes:
				out.type = UdataType::buffer;
				if (this->string_value_data.empty())
				{
					static char anchor = 0;
					out.data.buffer.start = &anchor;
					out.data.buffer.end = &anchor;
				}
				else
				{
					char *base = const_cast<char *>(this->string_value_data.data());
					out.data.buffer.start = base;
					out.data.buffer.end = base + this->string_value_data.size();
				}
				out.len = this->string_value_data.size();
				return true;
			case TreePayloadKind::pointer:
			case TreePayloadKind::object:
			case TreePayloadKind::custom:
				out.type = UdataType::void_p;
				out.data.p = this->pointer_value;
				out.len = 1;
				return true;
			case TreePayloadKind::udata:
				out = this->udata_value;
				return true;
		}
		return false;
	}

	bool tree_payload::to_int(long long &out) const
	{
		NumView n;

		if (this->kind_value == TreePayloadKind::boolean)
		{
			out = this->bool_value_data ? 1 : 0;
			return true;
		}
		if (this->kind_value == TreePayloadKind::integer)
		{
			out = this->int_value_data;
			return true;
		}
		if (this->kind_value == TreePayloadKind::unsigned_integer)
		{
			if (this->uint_value_data > (unsigned long long)std::numeric_limits<long long>::max()) return false;
			out = (long long)this->uint_value_data;
			return true;
		}
		if (this->kind_value == TreePayloadKind::real)
		{
			double d = this->real_value_data;
			if (!double_is_finite(d) || d < -9223372036854775808.0 || d >= 9223372036854775808.0) return false;
			{
				long long t = (long long)d;
				if ((double)t != d) return false;
				out = t;
				return true;
			}
		}
		if (this->kind_value != TreePayloadKind::udata) return false;
		n = udata_scalar_view(this->udata_value);
		if (n.cls == num_signed)
		{
			out = n.s;
			return true;
		}
		if (n.cls == num_unsigned)
		{
			if (n.u > (unsigned long long)std::numeric_limits<long long>::max()) return false;
			out = (long long)n.u;
			return true;
		}
		if (n.cls == num_real)
		{
			double d = n.d;
			if (!double_is_finite(d) || d < -9223372036854775808.0 || d >= 9223372036854775808.0) return false;
			{
				long long t = (long long)d;
				if ((double)t != d) return false;
				out = t;
				return true;
			}
		}
		return false;
	}

	bool tree_payload::to_uint(unsigned long long &out) const
	{
		NumView n;

		if (this->kind_value == TreePayloadKind::boolean)
		{
			out = this->bool_value_data ? 1ULL : 0ULL;
			return true;
		}
		if (this->kind_value == TreePayloadKind::unsigned_integer)
		{
			out = this->uint_value_data;
			return true;
		}
		if (this->kind_value == TreePayloadKind::integer)
		{
			if (this->int_value_data < 0) return false;
			out = (unsigned long long)this->int_value_data;
			return true;
		}
		if (this->kind_value == TreePayloadKind::real)
		{
			double d = this->real_value_data;
			if (!double_is_finite(d) || d < 0.0 || d >= 18446744073709551616.0) return false;
			{
				unsigned long long t = (unsigned long long)d;
				if ((double)t != d) return false;
				out = t;
				return true;
			}
		}
		if (this->kind_value != TreePayloadKind::udata) return false;
		n = udata_scalar_view(this->udata_value);
		if (n.cls == num_unsigned)
		{
			out = n.u;
			return true;
		}
		if (n.cls == num_signed)
		{
			if (n.s < 0) return false;
			out = (unsigned long long)n.s;
			return true;
		}
		if (n.cls == num_real)
		{
			double d = n.d;
			if (!double_is_finite(d) || d < 0.0 || d >= 18446744073709551616.0) return false;
			{
				unsigned long long t = (unsigned long long)d;
				if ((double)t != d) return false;
				out = t;
				return true;
			}
		}
		return false;
	}

	bool tree_payload::to_real(double &out) const
	{
		NumView n;

		if (this->kind_value == TreePayloadKind::boolean)
		{
			out = this->bool_value_data ? 1.0 : 0.0;
			return true;
		}
		if (this->kind_value == TreePayloadKind::integer)
		{
			out = (double)this->int_value_data;
			return true;
		}
		if (this->kind_value == TreePayloadKind::unsigned_integer)
		{
			out = (double)this->uint_value_data;
			return true;
		}
		if (this->kind_value == TreePayloadKind::real)
		{
			out = this->real_value_data;
			return true;
		}
		if (this->kind_value != TreePayloadKind::udata) return false;
		n = udata_scalar_view(this->udata_value);
		if (n.cls == num_none) return false;
		if (n.cls == num_signed) out = (double)n.s;
		else if (n.cls == num_unsigned) out = (double)n.u;
		else out = n.d;
		return true;
	}

	long long tree_payload::as_int() const
	{
		long long v = 0;

		if (this->to_int(v)) return v;
		if (this->kind_value == TreePayloadKind::real && double_is_finite(this->real_value_data) &&
			this->real_value_data >= -9223372036854775808.0 && this->real_value_data < 9223372036854775808.0)
		{
			return (long long)this->real_value_data;
		}
		if (this->kind_value == TreePayloadKind::udata)
		{
			NumView n = udata_scalar_view(this->udata_value);
			if (n.cls == num_real && double_is_finite(n.d) &&
				n.d >= -9223372036854775808.0 && n.d < 9223372036854775808.0)
			{
				return (long long)n.d;
			}
		}
		return 0;
	}

	unsigned long long tree_payload::as_uint() const
	{
		unsigned long long v = 0;

		if (this->to_uint(v)) return v;
		return 0;
	}

	double tree_payload::as_real() const
	{
		double v = 0.0;

		if (this->to_real(v)) return v;
		return 0.0;
	}

	// ------------------------------------------------------------------
	// Ordering / equality / hashing / formatting
	// ------------------------------------------------------------------

	namespace {

		enum Family
		{
			fam_none = 0,
			fam_numeric,
			fam_string,
			fam_wstring,
			fam_bytes,
			fam_pointer,
			fam_object,
			fam_typed_pointer,
			fam_custom
		};

		Family family_of(const tree_payload &p)
		{
			switch (p.kind())
			{
				case TreePayloadKind::none: return fam_none;
				case TreePayloadKind::boolean:
				case TreePayloadKind::integer:
				case TreePayloadKind::unsigned_integer:
				case TreePayloadKind::real: return fam_numeric;
				case TreePayloadKind::string: return fam_string;
				case TreePayloadKind::wstring: return fam_wstring;
				case TreePayloadKind::bytes: return fam_bytes;
				case TreePayloadKind::pointer: return fam_pointer;
				case TreePayloadKind::object: return fam_object;
				case TreePayloadKind::custom: return fam_custom;
				case TreePayloadKind::udata:
					switch (p.udata_type())
					{
						case UdataType::none: return fam_none;
						case UdataType::bool_b:
						case UdataType::char_c:
						case UdataType::unsigned_char_uc:
						case UdataType::wchart_wc:
						case UdataType::short_s:
						case UdataType::unsigned_short_us:
						case UdataType::int_i:
						case UdataType::unsigned_int_ui:
						case UdataType::long_l:
						case UdataType::unsigned_long_ul:
						case UdataType::long_long_ll:
						case UdataType::unsigned_long_long_ull:
						case UdataType::float_f:
						case UdataType::double_d: return fam_numeric;
						case UdataType::std_string_ss: return fam_string;
						case UdataType::std_wstring_sws: return fam_wstring;
						case UdataType::buffer: return fam_bytes;
						case UdataType::void_p: return fam_pointer;
						default:
							return udata_type_is_typed_pointer(p.udata_type()) ? fam_typed_pointer : fam_none;
					}
			}
			return fam_none;
		}

		bool is_null_string_payload(const tree_payload &p)
		{
			return p.kind() == TreePayloadKind::udata &&
				p.udata_type() == UdataType::std_string_ss &&
				p.udata_view() != nullptr && p.udata_view()->data.ss == nullptr;
		}

		bool is_null_wstring_payload(const tree_payload &p)
		{
			return p.kind() == TreePayloadKind::udata &&
				p.udata_type() == UdataType::std_wstring_sws &&
				p.udata_view() != nullptr && p.udata_view()->data.sws == nullptr;
		}

		bool is_null_buffer_payload(const tree_payload &p)
		{
			return p.kind() == TreePayloadKind::udata &&
				p.udata_type() == UdataType::buffer &&
				p.udata_view() != nullptr &&
				p.udata_view()->data.buffer.start == nullptr &&
				p.udata_view()->data.buffer.end == nullptr;
		}

		NumView numeric_view_of(const tree_payload &p)
		{
			NumView n;

			switch (p.kind())
			{
				case TreePayloadKind::boolean:
					n.cls = num_signed;
					n.s = p.bool_value() ? 1 : 0;
					break;
				case TreePayloadKind::integer:
					n.cls = num_signed;
					n.s = p.int_value();
					break;
				case TreePayloadKind::unsigned_integer:
					n.cls = num_unsigned;
					n.u = p.uint_value();
					break;
				case TreePayloadKind::real:
					n.cls = num_real;
					n.d = p.real_value();
					break;
				case TreePayloadKind::udata:
					n = udata_scalar_view(*p.udata_view());
					break;
				default:
					break;
			}
			return n;
		}

		unsigned long long payload_pointer_bits(const tree_payload &p)
		{
			if (p.kind() == TreePayloadKind::pointer) return pointer_bits(p.pointer());
			if (p.kind() == TreePayloadKind::udata && p.udata_type() == UdataType::void_p &&
				p.udata_view() != nullptr)
			{
				return pointer_bits(p.udata_view()->data.p);
			}
			return 0;
		}

		int compare_custom(const tree_payload &a, const tree_payload &b)
		{
			const tree_payload_ops *oa = a.ops();
			const tree_payload_ops *ob = b.ops();
			int tag_cmp;

			if (oa != nullptr && oa->tag != nullptr && ob != nullptr && ob->tag != nullptr)
			{
				tag_cmp = std::strcmp(oa->tag, ob->tag);
			}
			else if (oa != nullptr && oa->tag != nullptr) tag_cmp = 1;
			else if (ob != nullptr && ob->tag != nullptr) tag_cmp = -1;
			else tag_cmp = 0;
			if (tag_cmp != 0) return (tag_cmp < 0) ? -1 : 1;
			if (oa != nullptr && oa->compare != nullptr)
			{
				int c = oa->compare(a.custom_data(), a.custom_size(), b.custom_data(), b.custom_size());
				return (c < 0) ? -1 : ((c > 0) ? 1 : 0);
			}
			if (ob != nullptr && ob->compare != nullptr)
			{
				int c = ob->compare(a.custom_data(), a.custom_size(), b.custom_data(), b.custom_size());
				return (c < 0) ? -1 : ((c > 0) ? 1 : 0);
			}
			if (oa != nullptr && oa->equal != nullptr)
			{
				if (oa->equal(a.custom_data(), a.custom_size(), b.custom_data(), b.custom_size())) return 0;
				return cmp_unsigned(pointer_bits(a.custom_data()), pointer_bits(b.custom_data()));
			}
			if (ob != nullptr && ob->equal != nullptr)
			{
				if (ob->equal(a.custom_data(), a.custom_size(), b.custom_data(), b.custom_size())) return 1;
				return cmp_unsigned(pointer_bits(a.custom_data()), pointer_bits(b.custom_data()));
			}
			return cmp_unsigned(pointer_bits(a.custom_data()), pointer_bits(b.custom_data()));
		}

	} // namespace

	int tree_payload::compare(const tree_payload &other) const
	{
		Family fa = family_of(*this);
		Family fb = family_of(other);

		if (fa != fb) return (fa < fb) ? -1 : 1;
		switch (fa)
		{
			case fam_none:
				return 0;
			case fam_numeric:
				return cmp_num(numeric_view_of(*this), numeric_view_of(other));
			case fam_string:
			{
				bool na = is_null_string_payload(*this);
				bool nb = is_null_string_payload(other);
				if (na && nb) return 0;
				if (na) return -1;
				if (nb) return 1;
				return cmp_bytes(this->string_value_data, other.string_value_data);
			}
			case fam_wstring:
			{
				bool na = is_null_wstring_payload(*this);
				bool nb = is_null_wstring_payload(other);
				if (na && nb) return 0;
				if (na) return -1;
				if (nb) return 1;
				return cmp_wstring(this->wstring_value_data, other.wstring_value_data);
			}
			case fam_bytes:
			{
				bool na = is_null_buffer_payload(*this);
				bool nb = is_null_buffer_payload(other);
				if (na && nb) return 0;
				if (na) return -1;
				if (nb) return 1;
				return cmp_bytes(this->string_value_data, other.string_value_data);
			}
			case fam_pointer:
				return cmp_unsigned(payload_pointer_bits(*this), payload_pointer_bits(other));
			case fam_object:
				return cmp_unsigned(pointer_bits(this->pointer_value), pointer_bits(other.pointer_value));
			case fam_typed_pointer:
				return cmp_typed_pointer(this->udata_value, other.udata_value);
			case fam_custom:
				return compare_custom(*this, other);
		}
		return 0;
	}

	unsigned long long tree_payload::hash_bytes(const void *data, size_t size)
	{
		if (data == nullptr || size == 0) return fnv1a(nullptr, 0);
		return fnv1a((const unsigned char *)data, size);
	}

	unsigned long long tree_payload::hash_combine(unsigned long long seed, unsigned long long value)
	{
		seed ^= value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
		return seed;
	}

	unsigned long long tree_payload::hash() const
	{
		Family f = family_of(*this);

		switch (f)
		{
			case fam_none:
				return hash_text("none");
			case fam_numeric:
				return hash_num(numeric_view_of(*this));
			case fam_string:
			{
				if (is_null_string_payload(*this)) return hash_text("string:null");
				return hash_combine(hash_text("string"), fnv1a((const unsigned char *)this->string_value_data.data(), this->string_value_data.size()));
			}
			case fam_wstring:
			{
				if (is_null_wstring_payload(*this)) return hash_text("wstring:null");
				return hash_wstring(this->wstring_value_data);
			}
			case fam_bytes:
			{
				if (is_null_buffer_payload(*this)) return hash_text("bytes:null");
				return hash_combine(hash_text("bytes"), fnv1a((const unsigned char *)this->string_value_data.data(), this->string_value_data.size()));
			}
			case fam_pointer:
				return hash_combine(hash_text("ptr"), payload_pointer_bits(*this));
			case fam_object:
				return hash_combine(hash_text("object"), pointer_bits(this->pointer_value));
			case fam_typed_pointer:
				return hash_typed_pointer(this->udata_value);
			case fam_custom:
			{
				unsigned long long h = hash_text("custom");
				const tree_payload_ops *ops = this->ops_value;

				if (ops != nullptr) h = hash_combine(h, hash_text(ops->tag));
				if (ops != nullptr && ops->hash != nullptr)
				{
					return hash_combine(h, ops->hash(this->pointer_value, this->size_value));
				}
				return hash_combine(h, pointer_bits(this->pointer_value));
			}
		}
		return hash_text("none");
	}

	std::string tree_payload::type_tag() const
	{
		switch (this->kind_value)
		{
			case TreePayloadKind::none: return "none";
			case TreePayloadKind::boolean: return "bool";
			case TreePayloadKind::integer: return "i64";
			case TreePayloadKind::unsigned_integer: return "u64";
			case TreePayloadKind::real: return "f64";
			case TreePayloadKind::string: return "string";
			case TreePayloadKind::wstring: return "wstring";
			case TreePayloadKind::bytes: return "bytes";
			case TreePayloadKind::pointer: return "ptr";
			case TreePayloadKind::object: return "object";
			case TreePayloadKind::custom:
			{
				std::string tag = "custom.";
				if (this->ops_value != nullptr && this->ops_value->tag != nullptr) tag += this->ops_value->tag;
				return tag;
			}
			case TreePayloadKind::udata:
			{
				std::string tag = "udata.";
				tag += udata_type_name(this->udata_value.type);
				return tag;
			}
		}
		return "none";
	}

	std::string tree_payload::format() const
	{
		char buf[64];

		switch (this->kind_value)
		{
			case TreePayloadKind::none:
				return "none";
			case TreePayloadKind::boolean:
				return std::string("bool(") + (this->bool_value_data ? "true" : "false") + ")";
			case TreePayloadKind::integer:
				std::snprintf(buf, sizeof(buf), "int(%lld)", this->int_value_data);
				return buf;
			case TreePayloadKind::unsigned_integer:
				std::snprintf(buf, sizeof(buf), "uint(%llu)", this->uint_value_data);
				return buf;
			case TreePayloadKind::real:
				std::snprintf(buf, sizeof(buf), "real(%a)", this->real_value_data);
				return buf;
			case TreePayloadKind::string:
				return "string[" + std::to_string(this->string_value_data.size()) + "]:" + hex_bytes(this->string_value_data);
			case TreePayloadKind::wstring:
			{
				std::string out = "wstring[";
				size_t i;

				out += std::to_string(this->wstring_value_data.size());
				out += "]:";
				for (i = 0; i < this->wstring_value_data.size(); ++i)
				{
					char b[32];
					std::snprintf(b, sizeof(b), "%llx", (unsigned long long)(long long)this->wstring_value_data[i]);
					out += b;
				}
				return out;
			}
			case TreePayloadKind::bytes:
				return "bytes[" + std::to_string(this->string_value_data.size()) + "]:" + hex_bytes(this->string_value_data);
			case TreePayloadKind::pointer:
				return "pointer(" + format_pointer(this->pointer_value) + ")";
			case TreePayloadKind::object:
				return std::string("object(") + (this->owned_value ? "owned," : "") +
					format_pointer(this->pointer_value) + ")";
			case TreePayloadKind::custom:
			{
				std::string out = "custom(";
				out += (this->ops_value != nullptr && this->ops_value->tag != nullptr) ? this->ops_value->tag : "?";
				out += ",size=" + std::to_string(this->size_value);
				out += ",ptr=" + format_pointer(this->pointer_value) + ")";
				return out;
			}
			case TreePayloadKind::udata:
			{
				std::string out = "udata.";
				out += udata_type_name(this->udata_value.type);
				out += "(";
				out += this->format_udata_content();
				out += ")";
				return out;
			}
		}
		return "none";
	}

	std::string tree_payload::format_udata_content() const
	{
		char buf[128];

		switch (this->udata_value.type)
		{
			case UdataType::none:
				return "null";
			case UdataType::bool_b:
				return this->udata_value.data.b ? "true" : "false";
			case UdataType::char_c:
				std::snprintf(buf, sizeof(buf), "0x%02x", (unsigned int)(unsigned char)this->udata_value.data.c);
				return buf;
			case UdataType::unsigned_char_uc:
				std::snprintf(buf, sizeof(buf), "%u", (unsigned int)this->udata_value.data.uc);
				return buf;
			case UdataType::wchart_wc:
				std::snprintf(buf, sizeof(buf), "%lld", (long long)this->udata_value.data.wc);
				return buf;
			case UdataType::short_s:
				std::snprintf(buf, sizeof(buf), "%d", (int)this->udata_value.data.s);
				return buf;
			case UdataType::unsigned_short_us:
				std::snprintf(buf, sizeof(buf), "%u", (unsigned int)this->udata_value.data.us);
				return buf;
			case UdataType::int_i:
				std::snprintf(buf, sizeof(buf), "%d", this->udata_value.data.i);
				return buf;
			case UdataType::unsigned_int_ui:
				std::snprintf(buf, sizeof(buf), "%u", this->udata_value.data.ui);
				return buf;
			case UdataType::long_l:
				std::snprintf(buf, sizeof(buf), "%ld", this->udata_value.data.l);
				return buf;
			case UdataType::unsigned_long_ul:
				std::snprintf(buf, sizeof(buf), "%lu", this->udata_value.data.ul);
				return buf;
			case UdataType::long_long_ll:
				std::snprintf(buf, sizeof(buf), "%lld", this->udata_value.data.ll);
				return buf;
			case UdataType::unsigned_long_long_ull:
				std::snprintf(buf, sizeof(buf), "%llu", this->udata_value.data.ull);
				return buf;
			case UdataType::float_f:
				std::snprintf(buf, sizeof(buf), "%a", (double)this->udata_value.data.f);
				return buf;
			case UdataType::double_d:
				std::snprintf(buf, sizeof(buf), "%a", this->udata_value.data.d);
				return buf;
			case UdataType::void_p:
				return format_pointer(this->udata_value.data.p);
			case UdataType::std_string_ss:
				if (this->udata_null_value) return "null";
				return "[" + std::to_string(this->string_value_data.size()) + "]:" + hex_bytes(this->string_value_data);
			case UdataType::std_wstring_sws:
			{
				std::string out;
				size_t i;

				if (this->udata_null_value) return "null";
				out = "[" + std::to_string(this->wstring_value_data.size()) + "]:";
				for (i = 0; i < this->wstring_value_data.size(); ++i)
				{
					char b[32];
					std::snprintf(b, sizeof(b), "%llx", (unsigned long long)(long long)this->wstring_value_data[i]);
					out += b;
				}
				return out;
			}
			case UdataType::buffer:
				if (this->udata_null_value) return "null";
				return "[" + std::to_string(this->string_value_data.size()) + "]:" + hex_bytes(this->string_value_data);
			default:
				if (udata_type_is_typed_pointer(this->udata_value.type))
				{
					const void *p = udata_typed_pointer(this->udata_value);
					std::string out = format_pointer(p);
					out += ",len=" + std::to_string(this->udata_value.len);
					return out;
				}
				return "?";
		}
	}

	bool operator == (const tree_payload &a, const tree_payload &b)
	{
		return a.compare(b) == 0;
	}

	bool operator != (const tree_payload &a, const tree_payload &b)
	{
		return a.compare(b) != 0;
	}

	bool operator < (const tree_payload &a, const tree_payload &b)
	{
		return a.compare(b) < 0;
	}

	bool operator <= (const tree_payload &a, const tree_payload &b)
	{
		return a.compare(b) <= 0;
	}

	bool operator > (const tree_payload &a, const tree_payload &b)
	{
		return a.compare(b) > 0;
	}

	bool operator >= (const tree_payload &a, const tree_payload &b)
	{
		return a.compare(b) >= 0;
	}


	// ------------------------------------------------------------------
	// Payload text codec (G6)
	// ------------------------------------------------------------------

	const size_t tree_payload_codec::max_text;
	const size_t tree_payload_codec::max_tag;
	const size_t tree_payload_codec::max_udata_len;

	namespace {

		void pc_err(std::string *err, const char *msg)
		{
			if (err != nullptr) *err = msg;
		}

		bool pc_valid_tag_token(const std::string &tag)
		{
			size_t i;

			if (tag.empty() || tag.size() > 128) return false;
			for (i = 0; i < tag.size(); ++i)
			{
				char c = tag[i];

				if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
					(c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-')
				{
					continue;
				}
				return false;
			}
			return true;
		}

		bool pc_has_space(const std::string &s)
		{
			size_t i;

			for (i = 0; i < s.size(); ++i)
			{
				char c = s[i];

				if (c == ' ' || c == '\t' || c == '\r' || c == '\n') return true;
			}
			return false;
		}

		bool pc_hex_encode(const void *data, size_t size, std::string &out)
		{
			static const char digits[] = "0123456789abcdef";
			const unsigned char *p = (const unsigned char *)data;
			size_t i;

			out.clear();
			if (size == 0)
			{
				out = "-";
				return true;
			}
			if (size > tree_payload_codec::max_text / 2) return false;
			out.reserve(size * 2);
			for (i = 0; i < size; ++i)
			{
				out.push_back(digits[(p[i] >> 4) & 0x0f]);
				out.push_back(digits[p[i] & 0x0f]);
			}
			return true;
		}

		int pc_hex_digit(char c)
		{
			if (c >= '0' && c <= '9') return c - '0';
			if (c >= 'a' && c <= 'f') return c - 'a' + 10;
			if (c >= 'A' && c <= 'F') return c - 'A' + 10;
			return -1;
		}

		// Decode "-" (empty), "." (empty-marker when allow_dot), or even hex.
		bool pc_hex_decode(const std::string &token, std::string &out, bool allow_dot)
		{
			size_t i;

			out.clear();
			if (token == "-")
			{
				if (allow_dot) return true;
				return true;
			}
			if (allow_dot && token == ".") return true;
			if (token.empty() || (token.size() & 1) != 0) return false;
			if (token.size() > tree_payload_codec::max_text) return false;
			out.resize(token.size() / 2);
			for (i = 0; i < out.size(); ++i)
			{
				int hi = pc_hex_digit(token[i * 2]);
				int lo = pc_hex_digit(token[i * 2 + 1]);

				if (hi < 0 || lo < 0)
				{
					out.clear();
					return false;
				}
				out[i] = (char)((hi << 4) | lo);
			}
			return true;
		}

		bool pc_parse_ll(const std::string &token, long long &out)
		{
			char *end = nullptr;
			long long v;

			if (token.empty() || pc_has_space(token)) return false;
			if (token[0] == '-')
			{
				if (token.size() < 2 || token[1] < '0' || token[1] > '9') return false;
			}
			else if (token[0] < '0' || token[0] > '9')
			{
				return false;
			}
			errno = 0;
			v = std::strtoll(token.c_str(), &end, 10);
			if (errno == ERANGE || end != token.c_str() + token.size()) return false;
			out = v;
			return true;
		}

		bool pc_parse_ull(const std::string &token, unsigned long long &out)
		{
			char *end = nullptr;
			unsigned long long v;

			if (token.empty() || pc_has_space(token)) return false;
			if (token[0] < '0' || token[0] > '9') return false;
			errno = 0;
			v = std::strtoull(token.c_str(), &end, 10);
			if (errno == ERANGE || end != token.c_str() + token.size()) return false;
			out = v;
			return true;
		}

		bool pc_hex_bits(const std::string &token, unsigned long long &out, size_t bytes)
		{
			size_t i;
			unsigned long long v = 0;

			if (token.size() != bytes * 2) return false;
			for (i = 0; i < token.size(); ++i)
			{
				int d = pc_hex_digit(token[i]);

				if (d < 0) return false;
				v = (v << 4) | (unsigned long long)d;
			}
			out = v;
			return true;
		}

		bool pc_encode_double(double d, std::string &out)
		{
			unsigned long long bits = 0;
			char buf[32];
			int n;

			if (sizeof(double) != sizeof(bits)) return false;
			std::memcpy(&bits, &d, sizeof(d));
			n = std::snprintf(buf, sizeof(buf), "%016llx", bits);
			if (n <= 0) return false;
			out.assign(buf, (size_t)n);
			return true;
		}

		bool pc_decode_double(const std::string &token, double &out)
		{
			unsigned long long bits = 0;

			if (sizeof(double) != sizeof(bits)) return false;
			if (!pc_hex_bits(token, bits, 8)) return false;
			std::memcpy(&out, &bits, sizeof(out));
			return true;
		}

		bool pc_encode_float(float f, std::string &out)
		{
			unsigned int bits = 0;
			char buf[32];
			int n;

			if (sizeof(float) != sizeof(bits)) return false;
			std::memcpy(&bits, &f, sizeof(f));
			n = std::snprintf(buf, sizeof(buf), "%08x", bits);
			if (n <= 0) return false;
			out.assign(buf, (size_t)n);
			return true;
		}

		bool pc_decode_float(const std::string &token, float &out)
		{
			unsigned long long bits = 0;
			unsigned int b32;
			float f;

			if (sizeof(float) * 2 != 8 || sizeof(f) != sizeof(b32)) return false;
			if (!pc_hex_bits(token, bits, 4)) return false;
			b32 = (unsigned int)bits;
			std::memcpy(&f, &b32, sizeof(f));
			out = f;
			return true;
		}

		template <typename T>
		bool pc_range_signed(const std::string &token, T &out)
		{
			long long v = 0;

			if (!pc_parse_ll(token, v)) return false;
			if (v < (long long)std::numeric_limits<T>::min() ||
				v > (long long)std::numeric_limits<T>::max()) return false;
			out = (T)v;
			return true;
		}

		template <typename T>
		bool pc_range_unsigned(const std::string &token, T &out)
		{
			unsigned long long v = 0;

			if (!pc_parse_ull(token, v)) return false;
			if (v > (unsigned long long)std::numeric_limits<T>::max()) return false;
			out = (T)v;
			return true;
		}

		bool pc_encode_udata(const tree_payload &value, std::string &tag, std::string &text)
		{
			const Udata *u = value.udata_view();
			std::string data;
			char buf[64];
			int n;

			if (u == nullptr) return false;
			if (!udata_type_valid(u->type) || u->type == UdataType::none) return false;
			if (u->len > tree_payload_codec::max_udata_len) return false;
			tag = "udata.";
			tag += udata_type_name(u->type);
			switch (u->type)
			{
				case UdataType::bool_b:
					data = u->data.b ? "1" : "0";
					break;
				case UdataType::char_c:
					n = std::snprintf(buf, sizeof(buf), "%lld", (long long)(signed char)u->data.c);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::unsigned_char_uc:
					n = std::snprintf(buf, sizeof(buf), "%llu", (unsigned long long)u->data.uc);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::wchart_wc:
					n = std::snprintf(buf, sizeof(buf), "%lld", (long long)u->data.wc);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::short_s:
					n = std::snprintf(buf, sizeof(buf), "%lld", (long long)u->data.s);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::unsigned_short_us:
					n = std::snprintf(buf, sizeof(buf), "%llu", (unsigned long long)u->data.us);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::int_i:
					n = std::snprintf(buf, sizeof(buf), "%lld", (long long)u->data.i);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::unsigned_int_ui:
					n = std::snprintf(buf, sizeof(buf), "%llu", (unsigned long long)u->data.ui);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::long_l:
					n = std::snprintf(buf, sizeof(buf), "%lld", (long long)u->data.l);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::unsigned_long_ul:
					n = std::snprintf(buf, sizeof(buf), "%llu", (unsigned long long)u->data.ul);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::long_long_ll:
					n = std::snprintf(buf, sizeof(buf), "%lld", u->data.ll);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::unsigned_long_long_ull:
					n = std::snprintf(buf, sizeof(buf), "%llu", u->data.ull);
					data.assign(buf, (size_t)n);
					break;
				case UdataType::float_f:
					if (!pc_encode_float(u->data.f, data)) return false;
					break;
				case UdataType::double_d:
					if (!pc_encode_double(u->data.d, data)) return false;
					break;
				case UdataType::std_string_ss:
					if (u->data.ss == nullptr)
					{
						data = "-";
					}
					else if (value.string_value().empty())
					{
						data = ".";
					}
					else if (!pc_hex_encode(value.string_value().data(), value.string_value().size(), data))
					{
						return false;
					}
					break;
				case UdataType::buffer:
					if (u->data.buffer.start == nullptr && u->data.buffer.end == nullptr)
					{
						data = "-";
					}
					else if (value.string_value().empty())
					{
						data = ".";
					}
					else if (!pc_hex_encode(value.string_value().data(), value.string_value().size(), data))
					{
						return false;
					}
					break;
				default:
					return false;//wstring, pointer arrays and void* are runtime-only
			}
			n = std::snprintf(buf, sizeof(buf), "%llu", (unsigned long long)u->len);
			if (n <= 0) return false;
			text.assign(buf, (size_t)n);
			text.push_back(':');
			text += data;
			return text.size() <= tree_payload_codec::max_text;
		}

		bool pc_decode_udata(const std::string &tag, const std::string &text, tree_payload &out)
		{
			const char *name;
			UdataType type;
			Udata u;
			size_t colon;
			unsigned long long len = 0;
			std::string token;

			if (tag.compare(0, 6, "udata.") != 0) return false;
			name = tag.c_str() + 6;
			if (!udata_type_from_name(name, type)) return false;
			if (type == UdataType::none || type == UdataType::std_wstring_sws ||
				type == UdataType::void_p || type == UdataType::std_string_ss ||
				type == UdataType::buffer)
			{
				//string/buffer handled below; wstring/void*/arrays rejected
			}
			if (type == UdataType::std_wstring_sws || type == UdataType::void_p)
			{
				return false;
			}
			if (udata_type_is_typed_pointer(type)) return false;
			colon = text.find(':');
			if (colon == std::string::npos) return false;
			{
				std::string len_token = text.substr(0, colon);

				if (!pc_parse_ull(len_token, len)) return false;
				if (len > (unsigned long long)tree_payload_codec::max_udata_len) return false;
			}
			token = text.substr(colon + 1);
			if (token.empty() || pc_has_space(token)) return false;
			u = Udata();
			u.type = type;
			u.len = (size_t)len;
			switch (type)
			{
				case UdataType::bool_b:
					if (token != "0" && token != "1") return false;
					u.data.b = (token == "1");
					break;
				case UdataType::char_c:
				{
					signed char c = 0;

					if (!pc_range_signed(token, c)) return false;
					u.data.c = (char)c;
					break;
				}
				case UdataType::unsigned_char_uc:
				{
					unsigned char c = 0;

					if (!pc_range_unsigned(token, c)) return false;
					u.data.uc = c;
					break;
				}
				case UdataType::wchart_wc:
				{
					wchar_t wc = 0;

					if (!pc_range_signed(token, wc)) return false;
					u.data.wc = wc;
					break;
				}
				case UdataType::short_s:
				{
					short v = 0;

					if (!pc_range_signed(token, v)) return false;
					u.data.s = v;
					break;
				}
				case UdataType::unsigned_short_us:
				{
					unsigned short v = 0;

					if (!pc_range_unsigned(token, v)) return false;
					u.data.us = v;
					break;
				}
				case UdataType::int_i:
				{
					int v = 0;

					if (!pc_range_signed(token, v)) return false;
					u.data.i = v;
					break;
				}
				case UdataType::unsigned_int_ui:
				{
					unsigned int v = 0;

					if (!pc_range_unsigned(token, v)) return false;
					u.data.ui = v;
					break;
				}
				case UdataType::long_l:
					if (!pc_range_signed(token, u.data.l)) return false;
					break;
				case UdataType::unsigned_long_ul:
					if (!pc_range_unsigned(token, u.data.ul)) return false;
					break;
				case UdataType::long_long_ll:
					if (!pc_parse_ll(token, u.data.ll)) return false;
					break;
				case UdataType::unsigned_long_long_ull:
					if (!pc_parse_ull(token, u.data.ull)) return false;
					break;
				case UdataType::float_f:
					if (!pc_decode_float(token, u.data.f)) return false;
					break;
				case UdataType::double_d:
					if (!pc_decode_double(token, u.data.d)) return false;
					break;
				case UdataType::std_string_ss:
				{
					std::string content;

					if (token == "-")
					{
						u.data.ss = nullptr;
					}
					else if (token == ".")
					{
						content.clear();
						u.data.ss = &content;
					}
					else
					{
						if (!pc_hex_decode(token, content, false)) return false;
						u.data.ss = &content;
					}
					out = tree_payload::make_udata(u);
					return !out.is_none();
				}
				case UdataType::buffer:
				{
					static char empty_anchor = 0;
					std::string content;

					if (token == "-")
					{
						u.data.buffer.start = nullptr;
						u.data.buffer.end = nullptr;
					}
					else if (token == ".")
					{
						u.data.buffer.start = &empty_anchor;
						u.data.buffer.end = &empty_anchor;
					}
					else
					{
						if (!pc_hex_decode(token, content, false)) return false;
						{
							char *base = content.empty() ? &empty_anchor : &content[0];

							u.data.buffer.start = base;
							u.data.buffer.end = base + content.size();
						}
					}
					out = tree_payload::make_udata(u);
					return !out.is_none();
				}
				default:
					return false;
			}
			out = tree_payload::make_udata(u);
			return !out.is_none();
		}

		bool pc_decode_builtin(const std::string &tag, const std::string &text,
			tree_payload &out)
		{
			if (tag == "none")
			{
				if (text != "-") return false;
				out = tree_payload::make_none();
				return true;
			}
			if (tag == "bool")
			{
				if (text != "0" && text != "1") return false;
				out = tree_payload::make_bool(text == "1");
				return true;
			}
			if (tag == "i64")
			{
				long long v = 0;

				if (!pc_parse_ll(text, v)) return false;
				out = tree_payload::make_int(v);
				return true;
			}
			if (tag == "u64")
			{
				unsigned long long v = 0;

				if (!pc_parse_ull(text, v)) return false;
				out = tree_payload::make_uint(v);
				return true;
			}
			if (tag == "f64")
			{
				double d = 0.0;

				if (!pc_decode_double(text, d)) return false;
				out = tree_payload::make_real(d);
				return true;
			}
			if (tag == "string" || tag == "bytes")
			{
				std::string content;

				if (!pc_hex_decode(text, content, false)) return false;
				out = (tag == "string") ? tree_payload::make_string(content) :
					tree_payload::make_bytes(content);
				return true;
			}
			return false;
		}

	} // namespace

	bool tree_payload_codec::encode(const tree_payload &value, std::string &tag,
		std::string &text, std::string *err)
	{
		tag.clear();
		text.clear();
		if (err != nullptr) err->clear();
		switch (value.kind())
		{
			case TreePayloadKind::none:
				tag = "none";
				text = "-";
				return true;
			case TreePayloadKind::boolean:
				tag = "bool";
				text = value.bool_value() ? "1" : "0";
				return true;
			case TreePayloadKind::integer:
			{
				char buf[32];
				int n = std::snprintf(buf, sizeof(buf), "%lld", value.int_value());

				if (n <= 0) return false;
				tag = "i64";
				text.assign(buf, (size_t)n);
				return true;
			}
			case TreePayloadKind::unsigned_integer:
			{
				char buf[32];
				int n = std::snprintf(buf, sizeof(buf), "%llu", value.uint_value());

				if (n <= 0) return false;
				tag = "u64";
				text.assign(buf, (size_t)n);
				return true;
			}
			case TreePayloadKind::real:
				tag = "f64";
				if (!pc_encode_double(value.real_value(), text))
				{
					pc_err(err, "double layout unsupported");
					return false;
				}
				return true;
			case TreePayloadKind::string:
			case TreePayloadKind::bytes:
				tag = (value.kind() == TreePayloadKind::string) ? "string" : "bytes";
				if (!pc_hex_encode(value.string_value().data(), value.string_value().size(), text))
				{
					pc_err(err, "payload text too large");
					return false;
				}
				return true;
			case TreePayloadKind::wstring:
				pc_err(err, "wstring payload is not serializable");
				return false;
			case TreePayloadKind::pointer:
			case TreePayloadKind::object:
				pc_err(err, "pointer/object payload is not serializable");
				return false;
			case TreePayloadKind::custom:
			{
				const tree_payload_ops *ops = value.ops();

				if (ops == nullptr || ops->tag == nullptr ||
					!pc_valid_tag_token(ops->tag))
				{
					pc_err(err, "invalid custom ops");
					return false;
				}
				if (ops->to_text == nullptr)
				{
					pc_err(err, "custom payload has no to_text");
					return false;
				}
				tag = "custom.";
				tag += ops->tag;
				if (tag.size() > tree_payload_codec::max_tag + 7)
				{
					pc_err(err, "custom tag exceeds limit");
					return false;
				}
				{
					std::string raw;

					if (!ops->to_text(value.custom_data(), value.custom_size(), raw))
					{
						pc_err(err, "custom to_text failed");
						return false;
					}
					if (!pc_hex_encode(raw.data(), raw.size(), text))
					{
						pc_err(err, "payload text too large");
						return false;
					}
				}
				return true;
			}
			case TreePayloadKind::udata:
				if (!pc_encode_udata(value, tag, text))
				{
					tag.clear();
					text.clear();
					pc_err(err, "udata payload is not serializable");
					return false;
				}
				return true;
		}
		pc_err(err, "unsupported payload");
		return false;
	}

	bool tree_payload_codec::decode(const std::string &tag, const std::string &text,
		tree_payload &out, const tree_payload_registry *registry, std::string *err)
	{
		out = tree_payload();
		if (err != nullptr) err->clear();
		if (!pc_valid_tag_token(tag))
		{
			pc_err(err, "invalid payload tag");
			return false;
		}
		if (text.empty() || text.size() > max_text || pc_has_space(text) ||
			pc_has_space(tag))
		{
			pc_err(err, "invalid payload text");
			return false;
		}
		if (tag.compare(0, 7, "custom.") == 0)
		{
			std::string custom_tag = tag.substr(7);
			const tree_payload_ops *ops;
			std::string raw;
			void *data = nullptr;
			size_t size = 0;
			bool ok = false;

			if (custom_tag.empty() || custom_tag.size() > 64 ||
				!pc_valid_tag_token(custom_tag))
			{
				pc_err(err, "invalid custom tag");
				return false;
			}
			if (registry == nullptr)
			{
				pc_err(err, "custom payload requires registry");
				return false;
			}
			ops = registry->find(custom_tag.c_str());
			if (ops == nullptr)
			{
				pc_err(err, "unknown custom payload tag");
				return false;
			}
			if (ops->from_text == nullptr || ops->destroy == nullptr || ops->clone == nullptr)
			{
				pc_err(err, "custom ops lack from_text/clone/destroy");
				return false;
			}
			if (!pc_hex_decode(text, raw, false))
			{
				pc_err(err, "invalid custom payload hex");
				return false;
			}
			if (!ops->from_text(raw, &data, size))
			{
				pc_err(err, "custom from_text failed");
				return false;
			}
			out = tree_payload::make_custom(data, size, ops, true, &ok);
			if (!ok)
			{
				if (data != nullptr) ops->destroy(data, size);
				pc_err(err, "custom payload creation failed");
				return false;
			}
			return true;
		}
		if (tag.compare(0, 6, "udata.") == 0)
		{
			if (pc_decode_udata(tag, text, out)) return true;
			out = tree_payload();
			pc_err(err, "invalid udata payload");
			return false;
		}
		if (pc_decode_builtin(tag, text, out)) return true;
		out = tree_payload();
		pc_err(err, "unsupported payload tag");
		return false;
	}

} // namespace n_tree_payload
