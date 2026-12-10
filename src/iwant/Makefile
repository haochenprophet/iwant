MK_TAG = iwant

source_code = *.cpp

CFLAGS += \
	-std=gnu++11 \
	-DLINUX_OS -D$(main)_TEST=1 -D$(debug)_DEBUG=1 \
	-o $(MK_TAG) $(source_code) \
	-lpthread \
	-I./ -I../

all :
	g++ $(CFLAGS)

clean :
	rm -f $(MK_TAG) *.o *~ .*.swp
