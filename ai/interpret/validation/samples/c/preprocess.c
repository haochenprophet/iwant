#define VALUE 1
#if 0
print("bad");
#endif
#ifndef MISSING
print("ok");
#endif
#if VALUE
print("value");
#endif
#ifdef VALUE
print("defined");
#endif
