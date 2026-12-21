#ifndef TREE_OBJECT_H
#define TREE_OBJECT_H

#include "tree.h"

#include <string>
#include <vector>

namespace n_tree {

	//Snapshots an Object family tree into a Ctree: each node carries the live
	//Object* (non-owning), UUID, name/alias/action, 4D coordinates (x,y,z) and
	//time range (start/at/end). Cycles and shared children become ObjectRef
	//leaves; relations can be included as leaf Relation nodes.
	class Ctree_object_builder : public Object
	{
	public:
		std::string last_error;
	public:
		Ctree_object_builder();
		~Ctree_object_builder();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_object_builder); }

		int build(Ctree &out, Object *root_object, const CtreeBuildOptions &opt = CtreeBuildOptions());
	};

	//Builds time trees: a Ctimeline of TimePoints/objects, or a WorldTree made
	//of successive object-tree snapshots (world = moving objects and object trees).
	class Ctree_time_builder : public Object
	{
	public:
		std::string last_error;
	public:
		Ctree_time_builder();
		~Ctree_time_builder();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_time_builder); }

		//timeline_obj must be a Ctimeline* (accepted as Object* to keep the header light).
		int build_timeline(Ctree &out, Object *timeline_obj, const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_world(Ctree &out, const std::vector<Ctree *> &snapshots, const std::vector<long long> &times,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
	};

}

using namespace n_tree;

#endif
