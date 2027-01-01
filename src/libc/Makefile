MK_TAG = libc

source_code = *.cpp ../object/*.cpp ../cstdio/*.cpp ../cstdlib/*.cpp ../ctime/*.cpp \
	../ctype/*.cpp ../string/*.cpp ../wchar/*.cpp ../math/*.cpp

CFLAGS +=\
	-std=gnu++11 -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64 \
	-DLINUX_OS -DLIBC_CLI_TEST=1 \
	-o $(MK_TAG) $(source_code) \
	-lm -lpthread \
	-I./ -I../

all :
	g++ $(CFLAGS)

clean :
	rm -f $(MK_TAG) *.o *~ .*.swp
