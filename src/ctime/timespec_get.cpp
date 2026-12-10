#include "timespec_get.h"

#include <chrono>
#include <cstddef>

#ifndef TIME_UTC
#define TIME_UTC 1
#endif

int Ctimespec_get::my_init(void *p)
{
	this->name = "Ctimespec_get";
	this->alias = "timespec_get";
	return 0;
}

Ctimespec_get::Ctimespec_get()
{
	this->my_init();
}

Ctimespec_get::~Ctimespec_get()
{
}

int Ctimespec_get::timespec_get_c(struct timespec* ts, int base)
{
	if (ts == nullptr || base != TIME_UTC) return 0;
	std::chrono::system_clock::duration d = std::chrono::system_clock::now().time_since_epoch();
	std::chrono::seconds sec = std::chrono::duration_cast<std::chrono::seconds>(d);
	std::chrono::nanoseconds ns = std::chrono::duration_cast<std::chrono::nanoseconds>(d - sec);
	ts->tv_sec = (time_t)sec.count();
	ts->tv_nsec = (long)ns.count();
	return base;
}

#ifndef TIMESPEC_GET_TEST
#define TIMESPEC_GET_TEST 0//1
#endif

#if TIMESPEC_GET_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "TIMESPEC_GET_TEST\n\n";
	return 0;
}
#endif
