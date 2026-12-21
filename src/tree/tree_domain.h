#ifndef TREE_DOMAIN_H
#define TREE_DOMAIN_H

#include "tree.h"

#include <string>

namespace n_tree {

	//Builds resource/domain trees from a declarative CtreeSpec:
	//  power   -> PowerTree   (sources/rails/regulators/loads; voltage/current attrs)
	//  clock   -> ClockTree   (oscillators/PLLs/dividers/gates/domains; Hz/ns/phase)
	//  reset   -> ResetTree   (reset sources/domains/targets; polarity/sequence)
	//  voltage -> VoltageTree (rails/domains/thresholds; nominal/min/max mV)
	//  generic -> DomainTree / SpecTree for arbitrary problems.
	//The builder validates parent links/cycles and warns on malformed numeric
	//domain attributes, but keeps the tree buildable.
	class Ctree_domain_builder : public Object
	{
	public:
		std::string last_error;
	public:
		Ctree_domain_builder();
		~Ctree_domain_builder();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_domain_builder); }

		int build(Ctree &out, const std::string &domain, const CtreeSpec &spec,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_power_tree(Ctree &out, const CtreeSpec &spec,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_clock_tree(Ctree &out, const CtreeSpec &spec,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_reset_tree(Ctree &out, const CtreeSpec &spec,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_voltage_tree(Ctree &out, const CtreeSpec &spec,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_from_spec(Ctree &out, const CtreeSpec &spec,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
	};

}

using namespace n_tree;

#endif
