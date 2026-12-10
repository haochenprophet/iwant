// Combined native-comparison harness for cstdio / cstdlib / ctime / ctype.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cctype>
#include <cwctype>
#include <cstdarg>
#include <string>
#include <vector>

#if WINDOWS_OS
#include <io.h>
#include <fcntl.h>
#include <process.h>
#else
#include <unistd.h>
#endif

#include "cstdio/cstdio_all_h_include.h"
#include "cstdlib/cstdlib_all_h_include.h"
#include "ctime/ctime_all_h_include.h"
#include "ctype/ctype_all_h_include.h"
#include "string/string_all_h_include.h"
#include "wchar/wchar_all_h_include.h"

static int g_pass = 0;
static int g_fail = 0;

static void check(const char* name, bool ok)
{
	if (ok) { ++g_pass; printf("PASS  %s\n", name); }
	else { ++g_fail; printf("FAIL  %s\n", name); }
}

static std::string tmp_path(const char* tag)
{
	char path[512];
	const char* base = getenv("TEMP");
	if (base == nullptr) base = ".";
#if WINDOWS_OS
	snprintf(path, sizeof(path), "%s\\cstd_%s_%d.tmp", base, tag, (int)_getpid());
#else
	snprintf(path, sizeof(path), "%s/cstd_%s_%d.tmp", base, tag, (int)getpid());
#endif
	return std::string(path);
}

static int cmp_int(const void* a, const void* b)
{
	int x = *(const int*)a;
	int y = *(const int*)b;
	return (x > y) - (x < y);
}

static int call_vdprintf(int fd, const char* fmt, ...)
{
	va_list ap;
	int rc;
	va_start(ap, fmt);
	rc = Cvdprintf::vdprintf_c(fd, fmt, ap);
	va_end(ap);
	return rc;
}

int main()
{
	// ---------------- ctype: narrow ----------------
	{
		bool ok = true;
		for (int c = 0; c < 128; ++c)
		{
			unsigned char u = (unsigned char)c;
			ok = ok && (Cisalnum::isalnum_c(c) != 0) == (isalnum(u) != 0);
			ok = ok && (Cisalpha::isalpha_c(c) != 0) == (isalpha(u) != 0);
			ok = ok && (Cisblank::isblank_c(c) != 0) == (isblank(u) != 0);
			ok = ok && (Ciscntrl::iscntrl_c(c) != 0) == (iscntrl(u) != 0);
			ok = ok && (Cisdigit::isdigit_c(c) != 0) == (isdigit(u) != 0);
			ok = ok && (Cisgraph::isgraph_c(c) != 0) == (isgraph(u) != 0);
			ok = ok && (Cislower::islower_c(c) != 0) == (islower(u) != 0);
			ok = ok && (Cisprint::isprint_c(c) != 0) == (isprint(u) != 0);
			ok = ok && (Cispunct::ispunct_c(c) != 0) == (ispunct(u) != 0);
			ok = ok && (Cisspace::isspace_c(c) != 0) == (isspace(u) != 0);
			ok = ok && (Cisupper::isupper_c(c) != 0) == (isupper(u) != 0);
			ok = ok && (Cisxdigit::isxdigit_c(c) != 0) == (isxdigit(u) != 0);
			ok = ok && Ctolower::tolower_c(c) == tolower(u);
			ok = ok && Ctoupper::toupper_c(c) == toupper(u);
		}
		check("ctype narrow is*/to*", ok);
	}

	// ---------------- ctype: wide ----------------
	{
		wint_t chars[] = { L'A', L'a', L'0', L'9', L' ', L'\t', L'!', L'Z', L'z' };
		bool ok = true;
		for (size_t i = 0; i < sizeof(chars) / sizeof(chars[0]); ++i)
		{
			wint_t wc = chars[i];
			ok = ok && (Ciswalnum::iswalnum_c(wc) != 0) == (iswalnum(wc) != 0);
			ok = ok && (Ciswalpha::iswalpha_c(wc) != 0) == (iswalpha(wc) != 0);
			ok = ok && (Ciswblank::iswblank_c(wc) != 0) == (iswblank(wc) != 0);
			ok = ok && (Ciswcntrl::iswcntrl_c(wc) != 0) == (iswcntrl(wc) != 0);
			ok = ok && (Ciswdigit::iswdigit_c(wc) != 0) == (iswdigit(wc) != 0);
			ok = ok && (Ciswgraph::iswgraph_c(wc) != 0) == (iswgraph(wc) != 0);
			ok = ok && (Ciswlower::iswlower_c(wc) != 0) == (iswlower(wc) != 0);
			ok = ok && (Ciswprint::iswprint_c(wc) != 0) == (iswprint(wc) != 0);
			ok = ok && (Ciswpunct::iswpunct_c(wc) != 0) == (iswpunct(wc) != 0);
			ok = ok && (Ciswspace::iswspace_c(wc) != 0) == (iswspace(wc) != 0);
			ok = ok && (Ciswupper::iswupper_c(wc) != 0) == (iswupper(wc) != 0);
			ok = ok && (Ciswxdigit::iswxdigit_c(wc) != 0) == (iswxdigit(wc) != 0);
			ok = ok && Ctowlower::towlower_c(wc) == towlower(wc);
			ok = ok && Ctowupper::towupper_c(wc) == towupper(wc);
		}
		check("ctype wide is*/tow*", ok);
	}
	{
		wctype_t native_alpha = wctype("alpha");
		wctype_t wrapper_alpha = Cwctype::wctype_c("alpha");
		wctrans_t native_lower = wctrans("tolower");
		wctrans_t wrapper_lower = Cwctrans::wctrans_c("tolower");
		bool ok = native_alpha != 0 && wrapper_alpha != 0 && native_lower != 0 && wrapper_lower != 0;
		ok = ok && (Ciswctype::iswctype_c(L'A', wrapper_alpha) != 0) == (iswctype(L'A', native_alpha) != 0);
		ok = ok && Ctowctrans::towctrans_c(L'A', wrapper_lower) == towctrans(L'A', native_lower);
		check("ctype wctype/wctrans", ok);
	}

	// ---------------- cstdlib ----------------
	check("cstdlib abs", Cabs::abs_c(-7) == abs(-7));
	check("cstdlib labs/llabs", Clabs::labs_c(-9L) == labs(-9L) && Cllabs::llabs_c(-11LL) == llabs(-11LL));
	check("cstdlib atoi/atol/atoll", Catoi::atoi_c("-42") == atoi("-42") &&
		Catol::atol_c("123456") == atol("123456") && Catoll::atoll_c("9000000000") == atoll("9000000000"));
	check("cstdlib atof/strtod/strtof", Catof::atof_c("3.5") == atof("3.5") &&
		Cstrtod::strtod_c("2.25", nullptr) == strtod("2.25", nullptr) &&
		Cstrtof::strtof_c("1.5", nullptr) == strtof("1.5", nullptr));
	check("cstdlib strtol/strtoul", Cstrtol::strtol_c("0x2a", nullptr, 0) == 42 &&
		Cstrtoul::strtoul_c("777", nullptr, 8) == 511);
	{
		char* e1 = nullptr;
		char* e2 = nullptr;
		long long a = Cstrtoll::strtoll_c("1234567890123", &e1, 10);
		long long b = strtoll("1234567890123", &e2, 10);
		check("cstdlib strtoll/strtoull", a == b && Cstrtoull::strtoull_c("18446744073709551615", nullptr, 10) == 18446744073709551615ULL);
	}
	{
		int* p = (int*)Cmalloc::malloc_c(sizeof(int) * 3);
		p[0] = 1; p[1] = 2; p[2] = 3;
		int* q = (int*)Crealloc::realloc_c(p, sizeof(int) * 4);
		q[3] = 4;
		bool ok = q[0] == 1 && q[3] == 4;
		Cfree::free_c(q);
		int* z = (int*)Ccalloc::calloc_c(2, sizeof(int));
		ok = ok && z[0] == 0 && z[1] == 0;
		Cfree::free_c(z);
		check("cstdlib malloc/realloc/calloc/free", ok);
	}
	{
		int values[] = { 5, 2, 9, 1, 3 };
		Cqsort::qsort_c(values, 5, sizeof(int), cmp_int);
		int key = 9;
		int* found = (int*)Cbsearch::bsearch_c(&key, values, 5, sizeof(int), cmp_int);
		check("cstdlib qsort/bsearch", values[0] == 1 && values[4] == 9 && found != nullptr && *found == 9);
	}
	{
		div_t a = Cdiv_c::div_c(17, 5);
		ldiv_t b = Cldiv::ldiv_c(17L, 5L);
		lldiv_t c = Clldiv::lldiv_c(17LL, 5LL);
		check("cstdlib div/ldiv/lldiv", a.quot == 3 && a.rem == 2 && b.quot == 3 && c.quot == 3);
	}
	{
		Csrand::srand_c(1234);
		int r1 = Crand::rand_c();
		srand(1234);
		int r2 = rand();
		check("cstdlib rand/srand", r1 == r2);
	}
	check("cstdlib getenv", (getenv("PATH") == nullptr) || (Cgetenv::getenv_c("PATH") != nullptr));
	{
		const char* s = "A";
		wchar_t wc = 0;
		char back = 0;
		int n = Cmbtowc::mbtowc_c(&wc, s, 1);
		int m = Cwctomb::wctomb_c(&back, wc);
		check("cstdlib mbtowc/wctomb", n > 0 && m > 0 && back == 'A');
	}
	{
		wchar_t wbuf[4] = { 0 };
		char back[8] = { 0 };
		int ml = Cmblen::mblen_c("A", 1);
		size_t mw = Cmbstowcs::mbstowcs_c(wbuf, "A", 4);
		size_t wc = Cwcstombs::wcstombs_c(back, wbuf, 8);
		check("cstdlib mblen/mbstowcs/wcstombs", ml > 0 && mw == 1 && wc == 1 && wbuf[0] == L'A' && back[0] == 'A');
	}
	check("cstdlib strtold", Cstrtold::strtold_c("1.25", nullptr) == strtold("1.25", nullptr));

	// ---------------- ctime ----------------
	{
		time_t native = time(nullptr);
		time_t wrapper = Ctime::time_c(nullptr);
		check("ctime time", native > 0 && (wrapper == native || wrapper == native + 1));
	}
	check("ctime clock", Cclock::clock_c() >= 0);
	{
		std::time_t t = 1700000000;
		struct tm* g1 = gmtime(&t);
		struct tm* g2 = Cgmtime::gmtime_c(&t);
		struct tm* l1 = localtime(&t);
		struct tm* l2 = Clocaltime::localtime_c(&t);
		check("ctime gmtime/localtime", g1 && g2 && l1 && l2 &&
			g1->tm_year == g2->tm_year && g1->tm_mday == g2->tm_mday &&
			l1->tm_hour == l2->tm_hour);
	}
	{
		struct tm tmv;
		memset(&tmv, 0, sizeof(tmv));
		tmv.tm_year = 124; tmv.tm_mon = 0; tmv.tm_mday = 2;
		struct tm a = tmv;
		struct tm b = tmv;
		time_t ta = mktime(&a);
		time_t tb = Cmktime::mktime_c(&b);
		check("ctime mktime", ta == tb && ta > 0);
	}
	{
		struct tm tmv;
		memset(&tmv, 0, sizeof(tmv));
		tmv.tm_year = 124; tmv.tm_mon = 0; tmv.tm_mday = 2;
		tmv.tm_hour = 3; tmv.tm_min = 4; tmv.tm_sec = 5;
		char a[64];
		char b[64];
		size_t na = strftime(a, sizeof(a), "%Y-%m-%d %H:%M:%S", &tmv);
		size_t nb = Cstrftime::strftime_c(b, sizeof(b), "%Y-%m-%d %H:%M:%S", &tmv);
		check("ctime strftime", na == nb && strcmp(a, b) == 0);
	}
	{
		time_t t = 1700000000;
		char as_native[64];
		char as_wrapper[64];
		char ct_native[64];
		char ct_wrapper[64];
		struct tm* g = gmtime(&t);
		const char* n = asctime(g);
		const char* w = Casctime::asctime_c(g);
		snprintf(as_native, sizeof(as_native), "%s", n ? n : "");
		snprintf(as_wrapper, sizeof(as_wrapper), "%s", w ? w : "");
		const char* cn = ctime(&t);
		const char* cw = Cctime::ctime_c(&t);
		snprintf(ct_native, sizeof(ct_native), "%s", cn ? cn : "");
		snprintf(ct_wrapper, sizeof(ct_wrapper), "%s", cw ? cw : "");
		check("ctime asctime/ctime/difftime", strcmp(as_native, as_wrapper) == 0 &&
			strcmp(ct_native, ct_wrapper) == 0 &&
			Cdifftime::difftime_c(t, t - 10) == 10.0);
	}
	{
		struct timespec ts;
		memset(&ts, 0, sizeof(ts));
		int base = Ctimespec_get::timespec_get_c(&ts, TIME_UTC);
		check("ctime timespec_get", base == TIME_UTC && ts.tv_sec > 0 && ts.tv_nsec >= 0 && ts.tv_nsec < 1000000000L);
	}

	// ---------------- string ----------------
	{
		char a[32] = "alpha";
		char b[32] = "beta";
		char c[64];
		memset(c, 0, sizeof(c));
		Cstrcpy::strcpy_c(c, a);
		Cstrcat::strcat_c(c, b);
		check("string strlen/strcpy/strcat", Cstrlen::strlen_c(c) == strlen(c) && strcmp(c, "alphabeta") == 0);
		check("string strcmp/strncmp", Cstrcmp::strcmp_c(a, b) == strcmp(a, b) &&
			Cstrncmp::strncmp_c(a, "alphax", 5) == strncmp(a, "alphax", 5));
		check("string strchr/strstr", Cstrchr::strchr_c(c, 'b') == strchr(c, 'b') &&
			Cstrstr::strstr_c(c, "beta") == strstr(c, "beta"));
	}
	{
		char buf[16];
		Cmemset::memset_c(buf, 'x', sizeof(buf));
		Cmemcpy::memcpy_c(buf, "abc", 3);
		check("string mem*", buf[0] == 'a' && buf[2] == 'c' && Cmemcmp::memcmp_c(buf, "abc", 3) == 0 &&
			Cmemchr::memchr_c(buf, 'b', 3) == buf + 1);
	}
	{
		char src[8] = "abc";
		char dst[8] = "";
		Cmemmove::memmove_c(dst, src, 4);
		check("string memmove", strcmp(dst, "abc") == 0);
	}
	{
		char text[64] = "a,b,c";
		char copy[64];
		strcpy(copy, text);
		char* t1 = Cstrtok::strtok_c(copy, ",");
		char* t2 = Cstrtok::strtok_c(nullptr, ",");
		check("string strtok", t1 && t2 && strcmp(t1, "a") == 0 && strcmp(t2, "b") == 0);
	}
	{
		char dst[32];
		char dst2[32];
		memset(dst, 0, sizeof(dst));
		memset(dst2, 0, sizeof(dst2));
		Cstrncpy::strncpy_c(dst, "abc", 3);
		Cstrncat::strncat_c(dst, "de", 2);
		strncpy(dst2, "abc", 3);
		strncat(dst2, "de", 2);
		check("string strncpy/strncat", strcmp(dst, dst2) == 0);
	}
	{
		const char* s = "abc123";
		check("string strcspn/strspn", Cstrcspn::strcspn_c(s, "0123456789") == strcspn(s, "0123456789") &&
			Cstrspn::strspn_c(s, "abc") == strspn(s, "abc"));
	}
	{
		const char* s = "a/b/c";
		check("string strpbrk/strrchr", Cstrpbrk::strpbrk_c(s, "/") == strpbrk(s, "/") &&
			Cstrrchr::strrchr_c(s, '/') == strrchr(s, '/'));
	}
	{
		char a[64];
		char b[64];
		size_t na = Cstrxfrm::strxfrm_c(a, "alpha", sizeof(a));
		size_t nb = strxfrm(b, "alpha", sizeof(b));
		check("string strxfrm/strcoll", na == nb && strcmp(a, b) == 0 &&
			Cstrcoll::strcoll_c("alpha", "beta") == strcoll("alpha", "beta"));
	}
	check("string strerror", strcmp(Cstrerror::strerror_c(ENOENT), strerror(ENOENT)) == 0);
	{
		Cstring cs;
		Object home;
		cs.add_global_objects(&home);
		size_t once = home.family.size();
		cs.add_global_objects(&home);
		check("string package loader/idempotent", once == 23 && home.family.size() == once);
	}
	{
		Ccstdio pkg;
		Object home;
		pkg.add_global_objects(&home);
		size_t once = home.family.size();
		pkg.add_global_objects(&home);
		check("cstdio package loader/idempotent", once == 89 && home.family.size() == once);
	}
	{
		Ccstdlib pkg;
		Object home;
		pkg.add_global_objects(&home);
		size_t once = home.family.size();
		pkg.add_global_objects(&home);
		check("cstdlib package loader/idempotent", once == 39 && home.family.size() == once);
	}
	{
		Cctime pkg;
		Object home;
		pkg.add_global_objects(&home);
		size_t once = home.family.size();
		pkg.add_global_objects(&home);
		check("ctime package loader/idempotent", once == 10 && home.family.size() == once);
	}
	{
		Cctype pkg;
		Object home;
		pkg.add_global_objects(&home);
		size_t once = home.family.size();
		pkg.add_global_objects(&home);
		check("ctype package loader/idempotent", once == 33 && home.family.size() == once);
	}

	// ---------------- wchar ----------------
	{
		wchar_t a[32] = L"alpha";
		wchar_t b[32] = L"beta";
		wchar_t c[64] = L"";
		Cwcscpy::wcscpy_c(c, a);
		Cwcscat::wcscat_c(c, b);
		check("wchar wcslen/wcscpy/wcscat", Cwcslen::wcslen_c(c) == wcslen(c) && wcscmp(c, L"alphabeta") == 0);
		check("wchar wcscmp/wcschr/wcsstr", Cwcscmp::wcscmp_c(a, b) == wcscmp(a, b) &&
			Cwcschr::wcschr_c(c, L'b') == wcschr(c, L'b') &&
			Cwcsstr::wcsstr_c(c, L"beta") == wcsstr(c, L"beta"));
	}
	{
		wchar_t src[8] = L"abc";
		wchar_t dst[8] = L"";
		Cwmemcpy::wmemcpy_c(dst, src, 4);
		check("wchar wmem*", wcscmp(dst, L"abc") == 0 &&
			Cwmemchr::wmemchr_c(dst, L'b', 3) == wmemchr(dst, L'b', 3) &&
			Cwmemcmp::wmemcmp_c(dst, L"abc", 3) == 0);
	}
	{
		Cwchar pkg;
		Object home;
		pkg.add_global_objects(&home);
		size_t once = home.family.size();
		pkg.add_global_objects(&home);
		check("wchar package loader/idempotent", once == 21 && home.family.size() == once);
	}

	// ---------------- cstdio additions ----------------
	{
		std::string path = tmp_path("seek");
		FILE* f = Cfopen::fopen_c(path.c_str(), "wb+");
		bool ok = f != nullptr;
		if (f)
		{
			Cfwrite::fwrite_c("abcdef", 1, 6, f);
			Cfflush::fflush_c(f);
			ok = ok && Cfseeko::fseeko_c(f, 2, SEEK_SET) == 0;
			ok = ok && Cftello::ftello_c(f) == 2;
			Cfclose::fclose_c(f);
			remove(path.c_str());
		}
		check("cstdio fseeko/ftello", ok);
	}
	{
		std::string path = tmp_path("dprintf");
		int fd = open(path.c_str(), O_CREAT | O_TRUNC | O_WRONLY | O_BINARY, 0600);
		bool ok = fd >= 0;
		if (ok)
		{
			ok = Cdprintf::dprintf_c(fd, "D%d", 7) == 2;
			ok = ok && call_vdprintf(fd, "V%d", 8) == 2;
#if WINDOWS_OS
			_close(fd);
#else
			close(fd);
#endif
		}
		FILE* f = fopen(path.c_str(), "rb");
		char buf[32] = { 0 };
		size_t n = f ? fread(buf, 1, sizeof(buf) - 1, f) : 0;
		if (f) fclose(f);
		remove(path.c_str());
		check("cstdio dprintf/vdprintf", ok && n == 4 && strcmp(buf, "D7V8") == 0);
	}
	{
		bool ok = true;
		Cflockfile::flockfile_c(stdout);
		Cfunlockfile::funlockfile_c(stdout);
		ok = ok && Cftrylockfile::ftrylockfile_c(stdout) == 0;
		Cfunlockfile::funlockfile_c(stdout);
		check("cstdio flockfile family", ok);
	}

	printf("CSTD pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
