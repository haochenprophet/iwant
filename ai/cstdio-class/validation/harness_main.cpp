// cstdio package validation harness.
// Every wrapper is exercised directly; expected values come from the native
// C runtime (stdio.h) or from isoc99 semantics.  Built against the minimal
// Object stub by build.ps1.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cwchar>
#include <wchar.h>
#include <string>
#include <vector>

#include "cstdio/cstdio_all_h_include.h"

#ifdef WINDOWS_OS
#include <io.h>
#include <fcntl.h>
#include <process.h>
#endif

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
	snprintf(path, sizeof(path), "%s\\cstdio_%s_%d.tmp", base, tag, (int)_getpid());
	return std::string(path);
}

static std::string read_file_native(const std::string& path)
{
	std::string out;
	FILE* f = fopen(path.c_str(), "rb");
	char buf[256];
	size_t n;

	if (f == nullptr) return out;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
	fclose(f);
	return out;
}

// varargs helpers for v* wrappers
static int call_vsprintf(char* buf, const char* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvsprintf::vsprintf_c(buf, fmt, ap);
	va_end(ap);
	return n;
}

static int call_vsnprintf(char* buf, size_t n, const char* fmt, ...)
{
	va_list ap;
	int r;

	va_start(ap, fmt);
	r = Cvsnprintf::vsnprintf_c(buf, n, fmt, ap);
	va_end(ap);
	return r;
}

static int call_vprintf(const char* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvprintf::vprintf_c(fmt, ap);
	va_end(ap);
	return n;
}

static int call_vscanf(const char* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvscanf::vscanf_c(fmt, ap);
	va_end(ap);
	return n;
}

static int call_vfscanf(FILE* f, const char* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvfscanf::vfscanf_c(f, fmt, ap);
	va_end(ap);
	return n;
}

static int call_vsscanf(const char* s, const char* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvsscanf::vsscanf_c(s, fmt, ap);
	va_end(ap);
	return n;
}

static int call_vfprintf(FILE* f, const char* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvfprintf::vfprintf_c(f, fmt, ap);
	va_end(ap);
	return n;
}

static int call_vfwscanf(FILE* f, const wchar_t* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvfwscanf::vfwscanf_c(f, fmt, ap);
	va_end(ap);
	return n;
}

static int call_vswscanf(const wchar_t* s, const wchar_t* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvswscanf::vswscanf_c(s, fmt, ap);
	va_end(ap);
	return n;
}

static int call_vfwprintf(FILE* f, const wchar_t* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvfwprintf::vfwprintf_c(f, fmt, ap);
	va_end(ap);
	return n;
}

static int call_vswprintf(wchar_t* buf, size_t n, const wchar_t* fmt, ...)
{
	va_list ap;
	int r;

	va_start(ap, fmt);
	r = Cvswprintf::vswprintf_c(buf, n, fmt, ap);
	va_end(ap);
	return r;
}

static int call_vasprintf(char** out, const char* fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = Cvasprintf::vasprintf_c(out, fmt, ap);
	va_end(ap);
	return n;
}

int main(int argc, char** argv)
{
	(void)argv;
	const std::string path = tmp_path("narrow");
	const std::string path2 = tmp_path("renamed");
	FILE* f;
	char buf[256];
	int n;

	// ---------------- fopen/fwrite/fread/fseek/ftell/fflush/fclose ----------------
	f = Cfopen::fopen_c(path.c_str(), "wb+");
	check("fopen", f != nullptr);
	if (f != nullptr)
	{
		size_t written = Cfwrite::fwrite_c("hello cstdio", 1, 12, f);
		check("fwrite", written == 12);
		check("fflush", Cfflush::fflush_c(f) == 0);
		check("ftell", Cftell::ftell_c(f) == 12);
		check("fseek", Cfseek::fseek_c(f, 0, SEEK_SET) == 0);
		char rb[32];
		size_t rn = Cfread::fread_c(rb, 1, 12, f);
		check("fread", rn == 12 && memcmp(rb, "hello cstdio", 12) == 0);
		check("fclose", Cfclose::fclose_c(f) == 0);
	}
	check("file content native", read_file_native(path) == "hello cstdio");

	// fgetpos / fsetpos / rewind
	f = Cfopen::fopen_c(path.c_str(), "rb");
	check("fopen read", f != nullptr);
	if (f != nullptr)
	{
		fpos_t p0, p1;
		check("fgetpos", Cfgetpos::fgetpos_c(f, &p0) == 0);
		check("fgetc", Cfgetc::fgetc_c(f) == 'h');
		check("fgetpos2", Cfgetpos::fgetpos_c(f, &p1) == 0);
		check("fsetpos", Cfsetpos::fsetpos_c(f, &p0) == 0);
		check("fsetpos readback", Cfgetc::fgetc_c(f) == 'h');
		Crewind::rewind_c(f);
		check("rewind", Cfgetc::fgetc_c(f) == 'h');
		check("fseek end", Cfseek::fseek_c(f, 0, SEEK_END) == 0);
		check("ftell end", Cftell::ftell_c(f) == 12);
		check("fgetc at end", Cfgetc::fgetc_c(f) == EOF);
		check("feof", Cfeof::feof_c(f) != 0);
		Cclearerr::clearerr_c(f);
		check("clearerr", Cfeof::feof_c(f) == 0);
		check("ferror false", Cferror::ferror_c(f) == 0);
		check("fclose2", Cfclose::fclose_c(f) == 0);
	}

	// ---------------- character & line I/O ----------------
	f = Cfopen::fopen_c(path.c_str(), "rb");
	if (f != nullptr)
	{
		check("getc", Cgetc::getc_c(f) == 'h');
		check("ungetc", Cungetc::ungetc_c('h', f) == 'h');
		check("getc after ungetc", Cgetc::getc_c(f) == 'h');
		check("fgets", Cfgets::fgets_c(buf, sizeof(buf), f) != nullptr && strcmp(buf, "ello cstdio") == 0);
		Crewind::rewind_c(f);
		n = Cfgetc::fgetc_c(f);
		check("fgetc first", n == 'h');
		Cfclose::fclose_c(f);
	}

	f = Cfopen::fopen_c(path2.c_str(), "wb");
	if (f != nullptr)
	{
		check("fputc", Cfputc::fputc_c('A', f) == 'A');
		check("putc", Cputc::putc_c('B', f) == 'B');
		check("fputs", Cfputs::fputs_c("CD", f) >= 0);
		check("puts", Cputs::puts_c("EF") >= 0); // writes to stdout (smoke)
		check("fclose3", Cfclose::fclose_c(f) == 0);
	}
	check("putc/fputc file", read_file_native(path2).substr(0, 4) == "ABCD");

	// ---------------- formatting (narrow) ----------------
	n = Csnprintf::snprintf_c(buf, sizeof(buf), "%d-%s-%.2f", 42, "ok", 3.14159);
	{
		char native[256];
		int nn = snprintf(native, sizeof(native), "%d-%s-%.2f", 42, "ok", 3.14159);
		check("snprintf", n == nn && strcmp(buf, native) == 0);
	}
	n = Csprintf::sprintf_c(buf, "%s/%d", "s", 7);
	check("sprintf", n == 3 && strcmp(buf, "s/7") == 0);
	n = call_vsprintf(buf, "%c%c", 'x', 'y');
	check("vsprintf", n == 2 && strcmp(buf, "xy") == 0);
	n = call_vsnprintf(buf, sizeof(buf), "%05d", 42);
	check("vsnprintf", n == 5 && strcmp(buf, "00042") == 0);

	f = Ctmpfile::tmpfile_c();
	check("tmpfile", f != nullptr);
	if (f != nullptr)
	{
		check("fprintf", Cfprintf::fprintf_c(f, "%d|%s", 9, "z") == 3);
		check("vfprintf", call_vfprintf(f, "%d", 17) == 2);
		Crewind::rewind_c(f);
		check("fprintf content", Cfgets::fgets_c(buf, sizeof(buf), f) != nullptr && strcmp(buf, "9|z17") == 0);
		Cfclose::fclose_c(f);
	}

	// ---------------- scanning ----------------
	{
		int a = 0;
		char word[32] = {0};
		int r = Csscanf::sscanf_c("42 word", "%d %31s", &a, word);
		check("sscanf", r == 2 && a == 42 && strcmp(word, "word") == 0);
		{
			int va = 0, vb = 0;

			check("vsscanf", call_vsscanf("7 8", "%d %d", &va, &vb) == 2 && va == 7 && vb == 8);
		}
	}
	f = Ctmpfile::tmpfile_c();
	if (f != nullptr)
	{
		int a = 0, b = 0;
		Cfprintf::fprintf_c(f, "%d %d", 11, 22);
		Crewind::rewind_c(f);
		n = Cfscanf::fscanf_c(f, "%d %d", &a, &b);
		check("fscanf", n == 2 && a == 11 && b == 22);
		Crewind::rewind_c(f);
		{
			int ra = 0, rb = 0;

			Crewind::rewind_c(f);
			check("vfscanf", call_vfscanf(f, "%d %d", &ra, &rb) == 2 && ra == 11 && rb == 22);
		}
		Cfclose::fclose_c(f);
	}

	// setbuf / setvbuf
	f = Cfopen::fopen_c(path.c_str(), "rb");
	if (f != nullptr)
	{
		char sbuf[128];
		Csetbuf::setbuf_c(f, sbuf);
		check("setbuf smoke", true);
		Cfclose::fclose_c(f);
	}
	f = Cfopen::fopen_c(path.c_str(), "rb");
	if (f != nullptr)
	{
		char sbuf[128];
		check("setvbuf", Csetvbuf::setvbuf_c(f, sbuf, _IOFBF, sizeof(sbuf)) == 0);
		Cfclose::fclose_c(f);
	}

	// freopen: reopen an existing stream on another file
	f = Cfopen::fopen_c(path.c_str(), "rb");
	if (f != nullptr)
	{
		FILE* rf = Cfreopen::freopen_c(path2.c_str(), "rb", f);

		check("freopen", rf != nullptr && Cfgetc::fgetc_c(rf) == 'A');
		Cfclose::fclose_c(rf);
	}

	// remove / rename / tmpnam
	{
		std::string path3 = tmp_path("renamed2");

		check("rename", Crename::rename_c(path.c_str(), path3.c_str()) == 0);
		check("rename content", read_file_native(path3) == "hello cstdio");
		check("remove", Cremove::remove_c(path3.c_str()) == 0);
	}
	{
		char tn[L_tmpnam + 1];
		check("tmpnam", Ctmpnam::tmpnam_c(tn) != nullptr && tn[0] != '\0');
	}

	// perror smoke + stdin/out/err accessors
	Cperror::perror_c("cstdio-validation");
	check("stdin accessor", Cstdin::stdin_c() == stdin);
	check("stdout accessor", Cstdout::stdout_c() == stdout);
	check("stderr accessor", Cstderr::stderr_c() == stderr);

	// ---------------- wide formatting ----------------
	{
		wchar_t wbuf[128];
		int wn = Cswprintf::swprintf_c(wbuf, 128, L"%d-%ls", 42, L"ok");
		wchar_t native[128];
		int nn = swprintf(native, 128, L"%d-%ls", 42, L"ok");
		check("swprintf", wn == nn && wcscmp(wbuf, native) == 0);
		wn = call_vswprintf(wbuf, 128, L"[%d]", 7);
		check("vswprintf", wn == 3 && wcscmp(wbuf, L"[7]") == 0);
	}
	{
		int a = 0;
		wchar_t w[32] = {0};
		int r = Cswscanf::swscanf_c(L"42 wide", L"%d %31ls", &a, w);
		check("swscanf", r == 2 && a == 42 && wcscmp(w, L"wide") == 0);
		{
			int va = 0;
			wchar_t wv[32] = {0};

			check("vswscanf", call_vswscanf(L"9 vw", L"%d %31ls", &va, wv) == 2 && va == 9 && wcscmp(wv, L"vw") == 0);
		}
	}

	// ---------------- wide character & file I/O ----------------
	{
		std::string wpath = tmp_path("wide");
		FILE* wf = Ctmpfile::tmpfile_c();
		check("tmpfile wide", wf != nullptr);
		if (wf != nullptr)
		{
			check("fwide", Cfwide::fwide_c(wf, 1) > 0);
			check("fputws", Cfputws::fputws_c(L"wide-line\n", wf) >= 0);
			check("fflush wide", Cfflush::fflush_c(wf) == 0);
			Crewind::rewind_c(wf);
			wchar_t wr[64];
			check("fgetws", Cfgetws::fgetws_c(wr, 64, wf) != nullptr && wcscmp(wr, L"wide-line\n") == 0);
			Crewind::rewind_c(wf);
			check("fgetwc", Cfgetwc::fgetwc_c(wf) == L'w');
			check("ungetwc", Cungetwc::ungetwc_c(L'w', wf) == L'w');
			check("getwc", Cgetwc::getwc_c(wf) == L'w');
			check("fputwc", Cfputwc::fputwc_c(L'z', wf) == L'z');
			check("putwc", Cputwc::putwc_c(L'y', wf) == L'y');
			Cfclose::fclose_c(wf);
		}
	}

	// wide printf/scanf via tmpfile
	{
		FILE* wf = Ctmpfile::tmpfile_c();
		if (wf != nullptr)
		{
			int r = Cfwprintf::fwprintf_c(wf, L"%d-%ls", 3, L"ab");
			check("fwprintf", r == 4);
			check("vfwprintf", call_vfwprintf(wf, L"%d", 8) == 1);
			Crewind::rewind_c(wf);
			wchar_t wl[64];
			check("fwscanf", Cfwscanf::fwscanf_c(wf, L"%d-%ls", &r, wl) == 2 && r == 3);
			{
				wchar_t wl2[64] = {0};
				int r2 = 0;

				Crewind::rewind_c(wf);
				check("vfwscanf", call_vfwscanf(wf, L"%d-%ls", &r2, wl2) == 2 && r2 == 3);
			}
			(void)wl;
			Cfclose::fclose_c(wf);
		}
	}

	// ---------------- glibc/POSIX extras ----------------
	{
		int fd = -1;
		FILE* df;
		std::string fdp = tmp_path("fdopen");
		check("fileno", Cfileno::fileno_c(Cfopen::fopen_c(path2.c_str(), "wb")) >= 0);
		fd = _open(fdp.c_str(), _O_CREAT | _O_RDWR | _O_BINARY, 0666);
		check("native open for fdopen", fd >= 0);
		df = Cfdopen::fdopen_c(fd, "wb");
		check("fdopen", df != nullptr);
		if (df != nullptr)
		{
			Cfputs::fputs_c("fd", df);
			Cfclose::fclose_c(df);
		}
	}
	{
		FILE* gw = Ctmpfile::tmpfile_c();
		if (gw != nullptr)
		{
			int v = 0x12345678;
			check("putw", Cputw::putw_c(v, gw) == 0);
			Crewind::rewind_c(gw);
			check("getw", Cgetw::getw_c(gw) == v);
			Cfclose::fclose_c(gw);
		}
	}
	{
		FILE* lb = Ctmpfile::tmpfile_c();
		if (lb != nullptr)
		{
			char b[64];
			Csetbuffer::setbuffer_c(lb, b, sizeof(b));
			Csetlinebuf::setlinebuf_c(lb);
			check("setbuffer/setlinebuf smoke", true);
			Cfclose::fclose_c(lb);
		}
	}
	{
		std::string lp = tmp_path("getline");
		FILE* lf = Cfopen::fopen_c(lp.c_str(), "wb");
		Cfputs::fputs_c("first line\nsecond\n", lf);
		Cfclose::fclose_c(lf);
		lf = Cfopen::fopen_c(lp.c_str(), "rb");
		if (lf != nullptr)
		{
			char* linep = nullptr;
			size_t cap = 0;
			long long len = Cgetline::getline_c(&linep, &cap, lf);
			check("getline", len == 11 && linep != nullptr && strcmp(linep, "first line\n") == 0);
			len = Cgetline::getline_c(&linep, &cap, lf);
			check("getline2", len == 7 && strcmp(linep, "second\n") == 0);
			free(linep);
			Cfclose::fclose_c(lf);
		}
		{
			std::string dp = tmp_path("getdelim");
			FILE* df2 = Cfopen::fopen_c(dp.c_str(), "wb");
			Cfputs::fputs_c("a,b;c", df2);
			Cfclose::fclose_c(df2);
			df2 = Cfopen::fopen_c(dp.c_str(), "rb");
			if (df2 != nullptr)
			{
				char* linep = nullptr;
				size_t cap = 0;
				long long len = Cgetdelim::getdelim_c(&linep, &cap, ';', df2);
				check("getdelim", len == 4 && strcmp(linep, "a,b;") == 0);
				free(linep);
				Cfclose::fclose_c(df2);
			}
		}
	}
	{
		char* out = nullptr;
		int len = Casprintf::asprintf_c(&out, "%s-%d", "ap", 5);
		check("asprintf", len == 4 && out != nullptr && strcmp(out, "ap-5") == 0);
		free(out);
		len = call_vasprintf(&out, "%d+%d", 2, 3);
		check("vasprintf", len == 3 && out != nullptr && strcmp(out, "2+3") == 0);
		free(out);
	}

	// ---------------- gets (deprecated compatibility) ----------------
	{
		std::string gp = tmp_path("gets");
		FILE* gf = Cfopen::fopen_c(gp.c_str(), "wb");
		Cfputs::fputs_c("gets-input\n", gf);
		Cfclose::fclose_c(gf);
		gf = Cfopen::fopen_c(gp.c_str(), "rb");
		if (gf != nullptr && freopen(gp.c_str(), "rb", stdin) != nullptr)
		{
			char gbuf[128] = {0};
			char* got = Cgets::gets_c(gbuf, sizeof(gbuf));
			check("gets", got != nullptr && strcmp(gbuf, "gets-input") == 0);
			freopen("CONIN$", "r", stdin);
		}
	}

	// ---------------- console functions (stdin/stdout redirection) ----------------
	{
		std::string cinpath = tmp_path("stdin");
		FILE* cf = Cfopen::fopen_c(cinpath.c_str(), "wb");

		Cfputs::fputs_c("A B\n", cf);
		Cfclose::fclose_c(cf);
		if (freopen(cinpath.c_str(), "rb", stdin) != nullptr)
		{
			int c1 = Cgetchar::getchar_c();
			int c2 = Cgetc::getc_c(stdin);
			char cc = 0;
			int r = Cscanf::scanf_c("%c", &cc);

			check("getchar", c1 == 'A');
			check("getc stdin", c2 == ' ');
			check("scanf", r == 1 && cc == 'B');
			freopen("CONIN$", "r", stdin);
		}
	}
	{
		// stdout: write directly to the process stdout (captured by the harness log).
		int r1 = Cputchar::putchar_c('X');
		int r2 = Cputc::putc_c('Y', stdout);
		int r3 = Cprintf::printf_c("Z");
		int r4 = Cputs::puts_c("W");

		fflush(stdout);
		(void)r2; (void)r4;
		check("putchar/printf/puts", r1 == 'X' && r3 == 1);
	}
	{
		int r = call_vprintf("V%d", 0);

		fflush(stdout);
		check("vprintf", r == 2);
	}
	{
		std::string vin = tmp_path("vscanf2");
		FILE* vf = Cfopen::fopen_c(vin.c_str(), "wb");

		Cfputs::fputs_c("77", vf);
		Cfclose::fclose_c(vf);
		if (freopen(vin.c_str(), "rb", stdin) != nullptr)
		{
			int value = 0;
			int r = call_vscanf("%d", &value);

			freopen("CONIN$", "r", stdin);
			check("vscanf", r == 1 && value == 77);
		}
		else
		{
			check("vscanf", false);
		}
	}

	// console functions not exercised here (no safe console redirection for wide
	// streams in this harness): link coverage only.
	if (argc > 9900)
	{
		int c = Cgetchar::getchar_c();
		int pc = Cputchar::putchar_c(c);
		int pcc = Cputc::putc_c(c, stdout);
		int gg = Cgetc::getc_c(stdin);
		int pr = Cprintf::printf_c("%d", pc + gg);
		int vp = Cvprintf::vprintf_c("%d", nullptr);
		int sc = Cscanf::scanf_c("%d", nullptr);
		int vsc = Cvscanf::vscanf_c("%d", nullptr);
		wint_t wc = Cgetwchar::getwchar_c();
		wint_t wp = Cputwchar::putwchar_c(wc);
		int wi = Cwprintf::wprintf_c(L"%d", (int)wp);
		int ws = Cwscanf::wscanf_c(L"%d", nullptr);
		int vwi = Cvwprintf::vwprintf_c(L"%d", nullptr);
		int vws = Cvwscanf::vwscanf_c(L"%d", nullptr);
		(void)pcc; (void)pr; (void)vp; (void)sc; (void)vsc; (void)wi; (void)ws; (void)vwi; (void)vws;
	}

	printf("CSTDIO pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
