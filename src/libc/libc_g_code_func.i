#ifndef LIBC_G_CODE_FUNC_I
#define LIBC_G_CODE_FUNC_I
void libc_add_objects(Object *p)
{
	p->addMe(g_libc.where());
}
#endif
