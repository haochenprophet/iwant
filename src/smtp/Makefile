MK_TAG = smtp

MYSQL_CONCPP_DIR=../../mysql_connect

source_code = *.cpp ../*.cpp ../math/*.cpp ../file/*.cpp ../tree/*.cpp ../code/*.cpp ../stock/*.cpp ../time/*.cpp  ../symbol/*.cpp  ../make/*.cpp  ../build/*.cpp ../my_sql/*.cpp ../home/*.cpp ../syntax/*.cpp ../uri/*.cpp ../socket/*.cpp

CFLAGS +=\
	-std=gnu++11 -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64 \
	-DLINUX_OS -D$(main)_TEST=1 -D$(debug)_DEBUG=1 \
	-DSTATIC_CONCPP \
	-DIWANT_TLS_OPENSSL=1 \
	-Wl,-Bdynamic \
	-o $(MK_TAG) $(source_code) $(src) $(sql) \
	-lpthread -luuid -ldl -L/usr/lib/mysql -lmysqlclient -lz -lssl -lcrypto \
	-I./ -I../ -I $(MYSQL_CONCPP_DIR)/include

all:
	g++ $(CFLAGS)

clean:
	rm -f $(MK_TAG) *.o *~ .*.swp
