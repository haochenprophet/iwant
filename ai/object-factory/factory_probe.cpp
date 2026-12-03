// ai/object-factory/factory_probe.cpp
// Round 004 probe: the class factory API must compile and be usable.
#include "object/object.h"

class Cprobe_factory : public Object
{
public:
	Cprobe_factory() { this->name = "Cprobe_factory"; this->alias = "probe_factory"; }
};

REGISTER_OBJECT_CLASS(Cprobe_factory)

int probe_factory_check()
{
	Object *o = Object::create_by_name("Cprobe_factory");
	int n = Object::class_count();
	(void)o;//ownership: Object has no virtual dtor (known defect S1-1), do not delete via base here
	return n;
}
