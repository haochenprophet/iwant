#include "tree.h"

namespace n_tree {

	int Ctree::build_file_tree(const std::string &path, const CtreeBuildOptions &opt)
	{
		Ctree_file_builder builder;
		return builder.build_file_tree(*this, path, opt);
	}

	int Ctree::build_source_tree(const std::string &path, const CtreeBuildOptions &opt)
	{
		Ctree_file_builder builder;
		return builder.build_source_tree(*this, path, opt);
	}

	int Ctree::build_code_tree(const std::string &path, const std::string &lang, const CtreeBuildOptions &opt)
	{
		Ctree_code_builder builder;
		return builder.build(*this, path, lang, opt);
	}

	int Ctree::build_code_text(const std::string &source, const std::string &lang, const CtreeBuildOptions &opt)
	{
		Ctree_code_builder builder;
		return builder.build_text(*this, source, lang, opt);
	}

	int Ctree::build_knowledge_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt)
	{
		Ctree_knowledge_builder builder;
		return builder.build(*this, spec, opt);
	}

	int Ctree::build_from_outline(const std::string &text, const CtreeBuildOptions &opt)
	{
		Ctree_knowledge_builder builder;
		return builder.build_from_outline(*this, text, opt);
	}

	int Ctree::build_from_paths(const std::vector<std::string> &paths, const CtreeBuildOptions &opt)
	{
		Ctree_knowledge_builder builder;
		return builder.build_from_paths(*this, paths, opt);
	}

	int Ctree::build_domain_tree(const std::string &domain, const CtreeSpec &spec, const CtreeBuildOptions &opt)
	{
		Ctree_domain_builder builder;
		return builder.build(*this, domain, spec, opt);
	}

	int Ctree::build_power_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt)
	{
		Ctree_domain_builder builder;
		return builder.build_power_tree(*this, spec, opt);
	}

	int Ctree::build_clock_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt)
	{
		Ctree_domain_builder builder;
		return builder.build_clock_tree(*this, spec, opt);
	}

	int Ctree::build_reset_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt)
	{
		Ctree_domain_builder builder;
		return builder.build_reset_tree(*this, spec, opt);
	}

	int Ctree::build_voltage_tree(const CtreeSpec &spec, const CtreeBuildOptions &opt)
	{
		Ctree_domain_builder builder;
		return builder.build_voltage_tree(*this, spec, opt);
	}

	int Ctree::build_from_spec(const CtreeSpec &spec, const CtreeBuildOptions &opt)
	{
		Ctree_domain_builder builder;
		return builder.build_from_spec(*this, spec, opt);
	}

	int Ctree::build_object_tree(Object *object, const CtreeBuildOptions &opt)
	{
		Ctree_object_builder builder;
		return builder.build(*this, object, opt);
	}

	int Ctree::build_timeline_tree(Object *timeline, const CtreeBuildOptions &opt)
	{
		Ctree_time_builder builder;
		return builder.build_timeline(*this, timeline, opt);
	}

	int Ctree::build_world_tree(const std::vector<Ctree *> &snapshots, const std::vector<long long> &times,
		const CtreeBuildOptions &opt)
	{
		Ctree_time_builder builder;
		return builder.build_world(*this, snapshots, times, opt);
	}

}

using namespace n_tree;

#ifndef TREE_BUILD_TEST
#define TREE_BUILD_TEST 0//1
#endif

#if TREE_BUILD_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	return 0;
}
#endif
