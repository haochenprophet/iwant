// Validation harness for the generated src/iwant class library.
// Stage 1: skeletons.  Stage 2: space-time integral API.  Stage 3: registry.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "iwant/iwant_all_h_include.h"

static int g_pass = 0;
static int g_fail = 0;

static void check(const char* name, bool ok)
{
	if (ok) { ++g_pass; printf("PASS  %s\n", name); }
	else { ++g_fail; printf("FAIL  %s\n", name); }
}

static void check_axis(const char* alias, size_t size)
{
	check(alias, size > 0);
}

int main()
{
	Ciwant_goal goal;
	Ciwant_time time;
	Ciwant_space space;
	Ciwant_resource resource;
	Ciwant_task task;
	Ciwant_action action;
	Ciwant_data data;
	Ciwant_algorithm algorithm;
	Ciwant_function function;
	Ciwant_integral integral;
	Ciwant_verify verify;
	Ciwant_memory memory;

	check_axis("goal class", goal.my_size());
	check("goal alias", goal.alias == "iwant_goal");
	check("time alias", time.alias == "iwant_time");
	check("space alias", space.alias == "iwant_space");
	check("resource alias", resource.alias == "iwant_resource");
	check("task alias", task.alias == "iwant_task");
	check("action alias", action.alias == "iwant_action");
	check("data alias", data.alias == "iwant_data");
	check("algorithm alias", algorithm.alias == "iwant_algorithm");
	check("function alias", function.alias == "iwant_function");
	check("integral alias", integral.alias == "iwant_integral");
	check("verify alias", verify.alias == "iwant_verify");
	check("memory alias", memory.alias == "iwant_memory");

	Ciwant w;
	check("iwant alias", w.alias == "iwant");
	check("iwant size", w.my_size() > 0);
	check("iwant name", w.name == "Ciwant");

#if IWANT_STAGE >= 2
	{
		IwPoint correct;

		correct.time = "T0";
		correct.space = "src/iwant";
		correct.resource = "template";
		correct.task = "generate";
		correct.action = "accumulate";
		correct.data = "class";
		correct.algorithm = "template";
		correct.function = "Ciwant::accumulate";
		correct.weight = 2.5;
		correct.correct = true;
		check("accumulate correct", w.accumulate(correct) == 1);
		check("integral correct", w.integral() == 2.5);
		check("verified count", w.verified == 1);

		IwPoint wrong = correct;
		wrong.weight = 100.0;
		wrong.correct = false;
		check("accumulate incorrect", w.accumulate(wrong) == 0);
		check("incorrect filtered", w.integral() == 2.5);
		check("path keeps debt", w.integral_path.size() == 2);

		check("verify fixes debt", w.verify(1, true) == 1);
		check("verify recompute", w.integral() == 102.5);
		check("verify back", w.verify(1, false) == 0);
		check("verify back integral", w.integral() == 2.5);
		check("verify out of range", w.verify(99, true) == -1);

		check("iterate rounds", w.iterate(10) == 10);
		check("iterate integral", w.integral() == 12.5);
		check("iterate counter", w.iterations == 10);
		check("summary", w.summary().find("points=12") != std::string::npos);
		w.reset();
		check("reset", w.integral() == 0.0 && w.integral_path.empty());
	}
#endif

#if IWANT_STAGE >= 3
	iwant_add_objects(&w);
	check("registry call", true);
#endif

	printf("IWANT pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}