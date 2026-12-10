#ifndef IWANT_G_CODE_FUNC_I
#define IWANT_G_CODE_FUNC_I
namespace n_iwant {
void iwant_add_objects(Object *p)
{
	p->addMe(::g_iwant.where());
	p->addMe(::g_iwant_goal.where());
	p->addMe(::g_iwant_time.where());
	p->addMe(::g_iwant_space.where());
	p->addMe(::g_iwant_resource.where());
	p->addMe(::g_iwant_task.where());
	p->addMe(::g_iwant_action.where());
	p->addMe(::g_iwant_data.where());
	p->addMe(::g_iwant_algorithm.where());
	p->addMe(::g_iwant_function.where());
	p->addMe(::g_iwant_integral.where());
	p->addMe(::g_iwant_verify.where());
	p->addMe(::g_iwant_memory.where());
}
}
#endif
