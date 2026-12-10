#ifndef WCHAR_G_CODE_FUNC_I
#define WCHAR_G_CODE_FUNC_I
void wchar_add_objects(Object *p)
{
	p->addMe(g_wcslen.where());
	p->addMe(g_wcscpy.where());
	p->addMe(g_wcsncpy.where());
	p->addMe(g_wcscat.where());
	p->addMe(g_wcsncat.where());
	p->addMe(g_wcscmp.where());
	p->addMe(g_wcsncmp.where());
	p->addMe(g_wcschr.where());
	p->addMe(g_wcsrchr.where());
	p->addMe(g_wcsstr.where());
	p->addMe(g_wcscspn.where());
	p->addMe(g_wcsspn.where());
	p->addMe(g_wcspbrk.where());
	p->addMe(g_wmemcpy.where());
	p->addMe(g_wmemmove.where());
	p->addMe(g_wmemset.where());
	p->addMe(g_wmemcmp.where());
	p->addMe(g_wmemchr.where());
	p->addMe(g_wcscoll.where());
	p->addMe(g_wcsxfrm.where());
	p->addMe(g_wchar.where());
}
#endif
