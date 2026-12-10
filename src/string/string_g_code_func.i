#ifndef STRING_G_CODE_FUNC_I
#define STRING_G_CODE_FUNC_I
void string_add_objects(Object *p)
{
	p->addMe(g_memchr.where());
	p->addMe(g_memcmp.where());
	p->addMe(g_memcpy.where());
	p->addMe(g_memmove.where());
	p->addMe(g_memset.where());
	p->addMe(g_strcat.where());
	p->addMe(g_strchr.where());
	p->addMe(g_strcmp.where());
	p->addMe(g_strcoll.where());
	p->addMe(g_strcpy.where());
	p->addMe(g_strcspn.where());
	p->addMe(g_strerror.where());
	p->addMe(g_strlen.where());
	p->addMe(g_strncat.where());
	p->addMe(g_strncmp.where());
	p->addMe(g_strncpy.where());
	p->addMe(g_strpbrk.where());
	p->addMe(g_strrchr.where());
	p->addMe(g_strspn.where());
	p->addMe(g_strstr.where());
	p->addMe(g_strtok.where());
	p->addMe(g_strxfrm.where());
	p->addMe(g_string.where());
}
#endif
