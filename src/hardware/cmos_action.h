#ifndef CMOS_ACTION_H
#define CMOS_ACTION_H
#include "object/object.h"

enum class CmosAtcionClass
{
	none,
	read,
	write,
	rw,//read and write
	dump,
	_and,
	_or,
	chksum,
};

enum class CmosAtcion {
	none,//for 0 action
//Read
	read,
	r,
	R,
//Dump
	dump,
	d,
	D,
//write
	write,
	w,
	W,
//read and write
	rw,
	RW,
//bit and 
	_and,
	a,
	A,
//bit OR 
	_or,
	o,
	O,
//chksum
	chksum,
	C,
	c,
};

//CLI help text: defined here so cmos_action.i and other TUs share one copy.
//read
#define CMOS_READ_HELP "read <index>"
#define CMOS_r_HELP    "r    <index>"
#define CMOS_R_HELP    "R    <index>"

//dump
#define CMOS_DUMP_HELP "dump [start] [end]"
#define CMOS_d_HELP    "d    [start] [end]"
#define CMOS_D_HELP    "D    [start] [end]"


//read and write
#define CMOS_rw_HELP "rw <index> <data>"
#define CMOS_RW_HELP "RW <index> <data>"


//write
#define CMOS_WRITE_HELP "write <index> <data>"
#define CMOS_w_HELP     "w     <index> <data>"
#define CMOS_W_HELP     "W     <index> <data>"

//and
#define CMOS_AND_HELP "and <index> <data>"
#define CMOS_a_HELP   "a   <index> <data>"
#define CMOS_A_HELP   "A   <index> <data>"

//or
#define CMOS_OR_HELP "or <index> <data>"
#define CMOS_o_HELP  "o  <index> <data>"
#define CMOS_O_HELP  "O  <index> <data>"

//or
#define CMOS_CHKSUM_HELP "chksum"
#define CMOS_c_HELP  "c"
#define CMOS_C_HELP  "C"

#endif
