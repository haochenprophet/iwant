#include "tree_centroid.h"

#include <climits>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace
{
	//Sentinel for "no marked node reaches this centroid"; real distances are at
	//most n-1, far below this bound.
	static const long long centroid_inf = (1LL << 60);

	//Map a node pointer to its index in the current snapshot; false when the
	//pointer is null or not part of the indexed tree.
	static bool centroid_lookup(const std::map<const tree_node *, size_t> &index,
		const tree_node *node, size_t &out)
	{
		std::map<const tree_node *, size_t>::const_iterator it;

		if (node == nullptr) return false;
		it = index.find(node);
		if (it == index.end()) return false;
		out = it->second;
		return true;
	}

	//Record a short validation reason plus an optional offending index.
	static bool centroid_fail(std::string *err, const char *reason, size_t index = SIZE_MAX)
	{
		if (err != nullptr)
		{
			char buf[64];
			int n;

			err->assign(reason);
			if (index != SIZE_MAX)
			{
				n = std::snprintf(buf, sizeof(buf), " at index %llu", (unsigned long long)index);
				if (n > 0) err->append(buf, (size_t)n);
			}
		}
		return false;
	}
}

int Ctree_centroid::my_init(void *p)
{
	this->name = "Ctree_centroid";
	this->alias = "tree_centroid";
	return 0;
}

Ctree_centroid::Ctree_centroid()
{
	this->root_node = nullptr;
	this->max_depth_value = -1;
	this->marked_count_value = 0;
	this->my_init();
}

//Construct a decomposition for root; same contract as build().
Ctree_centroid::Ctree_centroid(tree_node *root)
{
	this->root_node = nullptr;
	this->max_depth_value = -1;
	this->marked_count_value = 0;
	this->my_init();
	this->build(root);
}

//The snapshot only owns its containers and node pointers, never caller nodes.
Ctree_centroid::~Ctree_centroid()
{
	this->clear();
}

//Drop every derived array, the map and all marks; caller nodes stay untouched
//and the object may be rebuilt.
void Ctree_centroid::clear()
{
	this->root_node = nullptr;
	this->max_depth_value = -1;
	this->nodes.clear();
	this->centroid_parent_index.clear();
	this->centroid_depth_value.clear();
	this->paths.clear();
	this->best.clear();
	this->marked.clear();
	this->marked_count_value = 0;
	this->index.clear();
}

//Build the centroid decomposition from child links (node->parent is ignored).
//Discovery rejects null children, shared nodes and cycles.  Component
//collection, centroid selection and the distance pass all use explicit work
//stacks, so even a 100k-deep chain never touches the call stack.  Every node
//becomes a centroid exactly once and paths[node] receives (centroid, distance)
//entries in root-centroid-to-own-centroid order.
bool Ctree_centroid::build(tree_node *root)
{
	std::vector<size_t> parent_index;
	std::vector<tree_node *> pending;
	std::vector<std::vector<size_t> > adj;
	std::vector<char> removed;
	std::vector<size_t> local_of;
	std::vector<size_t> task_start;
	std::vector<size_t> task_parent;
	std::vector<size_t> comp;
	std::vector<size_t> comp_parent;
	std::vector<size_t> stack;
	std::vector<size_t> sub;
	std::vector<size_t> max_part;
	std::vector<size_t> queue;
	std::vector<int> dist;
	size_t n;
	size_t i;
	size_t k;
	size_t selected = 0;

	this->clear();
	if (root == nullptr) return true;

	//Discover nodes from sub_node only; parent_index[i] < i for every non-root.
	this->root_node = root;
	this->nodes.push_back(root);
	this->index[root] = 0;
	parent_index.push_back(SIZE_MAX);
	pending.push_back(root);
	while (!pending.empty())
	{
		tree_node *u = pending.back();
		size_t u_index = this->index[u];

		pending.pop_back();
		for (tree_sub_node::const_iterator it = u->sub_node.begin(); it != u->sub_node.end(); ++it)
		{
			tree_node *c = (tree_node *)*it;

			if (c == nullptr || this->index.count(c) != 0)
			{
				//Null child, second appearance of a node, or an edge back to
				//an indexed node: reject and leave an empty snapshot.
				this->clear();
				return false;
			}
			this->index[c] = this->nodes.size();
			this->nodes.push_back(c);
			parent_index.push_back(u_index);
			pending.push_back(c);
		}
	}
	n = this->nodes.size();
	if (n > (size_t)INT_MAX)
	{
		//Depths and distances are stored as int and must fit a node count.
		this->clear();
		return false;
	}

	//Undirected adjacency: root at 0, every other node linked to its parent.
	adj.assign(n, std::vector<size_t>());
	for (i = 1; i < n; ++i)
	{
		size_t p = parent_index[i];

		adj[p].push_back(i);
		adj[i].push_back(p);
	}
	this->centroid_parent_index.assign(n, SIZE_MAX);
	this->centroid_depth_value.assign(n, -1);
	this->paths.assign(n, std::vector<Entry>());
	this->best.assign(n, centroid_inf);
	this->marked.assign(n, 0);
	this->marked_count_value = 0;
	this->max_depth_value = -1;
	removed.assign(n, 0);
	local_of.assign(n, SIZE_MAX);
	task_start.push_back(0);
	task_parent.push_back(SIZE_MAX);

	//Each task is one still-connected component plus the centroid that split
	//it from its parent.  LIFO processing visits parents before children, so
	//paths[] entries land in root-to-node order.
	while (!task_start.empty())
	{
		size_t start = task_start.back();
		size_t parent_centroid = task_parent.back();
		size_t total;
		size_t centroid_local = SIZE_MAX;
		size_t centroid;
		int centroid_depth;

		task_start.pop_back();
		task_parent.pop_back();

		//Collect the component in iterative DFS order (parent before child) on
		//nodes not removed yet.  The adjacency is a tree, so skipping the
		//traversal parent visits each component node exactly once.
		comp.clear();
		comp_parent.clear();
		stack.clear();
		local_of[start] = 0;
		comp.push_back(start);
		comp_parent.push_back(SIZE_MAX);
		stack.push_back(start);
		while (!stack.empty())
		{
			size_t u = stack.back();
			size_t u_local = local_of[u];
			size_t parent_local = comp_parent[u_local];
			size_t parent_global = (parent_local == SIZE_MAX) ? SIZE_MAX : comp[parent_local];

			stack.pop_back();
			for (k = 0; k < adj[u].size(); ++k)
			{
				size_t v = adj[u][k];

				if (removed[v] || v == parent_global) continue;
				local_of[v] = comp.size();
				comp.push_back(v);
				comp_parent.push_back(u_local);
				stack.push_back(v);
			}
		}
		total = comp.size();

		//Subtree sizes in the traversal tree, bottom-up.
		sub.assign(total, 1);
		for (i = total; i > 1; --i)
		{
			size_t child = i - 1;

			sub[comp_parent[child]] += sub[child];
		}

		//Largest piece left after removing each candidate: the parent side has
		//total - sub[i] nodes and every traversal child contributes its size.
		max_part.assign(total, 0);
		for (i = 0; i < total; ++i) max_part[i] = total - sub[i];
		for (i = 1; i < total; ++i)
		{
			size_t p = comp_parent[i];

			if (sub[i] > max_part[p]) max_part[p] = sub[i];
		}
		//A centroid keeps every piece at most total/2; on ties take the
		//smallest node index so the decomposition is deterministic.
		for (i = 0; i < total; ++i)
		{
			if (max_part[i] * 2 > total) continue;
			if (centroid_local == SIZE_MAX || comp[i] < comp[centroid_local]) centroid_local = i;
		}
		if (centroid_local == SIZE_MAX) centroid_local = 0;//unreachable for a tree
		centroid = comp[centroid_local];

		//Link the new centroid into the centroid tree.
		centroid_depth = (parent_centroid == SIZE_MAX) ?
			0 : (this->centroid_depth_value[parent_centroid] + 1);
		this->centroid_parent_index[centroid] = parent_centroid;
		this->centroid_depth_value[centroid] = centroid_depth;
		if (centroid_depth > this->max_depth_value) this->max_depth_value = centroid_depth;
		++selected;

		//Distances from the centroid to every node of its component; removing
		//the centroid is not marked yet, and removed ancestors are skipped, so
		//the BFS cannot leave the component.
		dist.assign(total, -1);
		queue.clear();
		queue.push_back(centroid_local);
		dist[centroid_local] = 0;
		for (i = 0; i < queue.size(); ++i)
		{
			size_t u_local = queue[i];
			size_t u = comp[u_local];

			for (k = 0; k < adj[u].size(); ++k)
			{
				size_t v = adj[u][k];
				size_t v_local;

				if (removed[v]) continue;
				v_local = local_of[v];
				if (v_local >= total || dist[v_local] != -1) continue;
				dist[v_local] = dist[u_local] + 1;
				queue.push_back(v_local);
			}
		}
		if (queue.size() != total)
		{
			//Defensive only: the component must be connected in the tree.
			this->clear();
			return false;
		}
		for (i = 0; i < total; ++i)
		{
			this->paths[comp[i]].push_back(Entry(centroid, dist[i]));
		}

		//Split the component: each still-present neighbour of the centroid
		//becomes an independent child component.
		removed[centroid] = 1;
		for (k = 0; k < adj[centroid].size(); ++k)
		{
			size_t v = adj[centroid][k];

			if (removed[v]) continue;
			task_start.push_back(v);
			task_parent.push_back(centroid);
		}
	}
	if (selected != n)
	{
		//Defensive only: every node is selected as a centroid exactly once.
		this->clear();
		return false;
	}
	return true;
}

bool Ctree_centroid::contains(const tree_node *node) const
{
	if (node == nullptr) return false;
	return this->index.count(node) != 0;
}

//Root of the centroid tree (parent SIZE_MAX): the first centroid chosen.
tree_node *Ctree_centroid::centroid_root() const
{
	size_t i;

	if (this->nodes.empty()) return nullptr;
	for (i = 0; i < this->nodes.size() && i < this->centroid_parent_index.size(); ++i)
	{
		if (this->centroid_parent_index[i] == SIZE_MAX) return this->nodes[i];
	}
	return nullptr;
}

tree_node *Ctree_centroid::centroid_parent(const tree_node *node) const
{
	size_t idx;
	size_t p;

	if (!centroid_lookup(this->index, node, idx)) return nullptr;
	if (idx >= this->centroid_parent_index.size() || idx >= this->nodes.size()) return nullptr;
	p = this->centroid_parent_index[idx];
	if (p == SIZE_MAX || p >= this->nodes.size()) return nullptr;
	return this->nodes[p];
}

int Ctree_centroid::centroid_depth(const tree_node *node) const
{
	size_t idx;

	if (!centroid_lookup(this->index, node, idx)) return -1;
	if (idx >= this->centroid_depth_value.size()) return -1;
	return this->centroid_depth_value[idx];
}

//Clear out, then copy the root..node centroid chain that build() recorded.
bool Ctree_centroid::centroid_ancestors(const tree_node *node, std::vector<tree_node *> &out) const
{
	size_t idx;
	size_t i;

	out.clear();
	if (!centroid_lookup(this->index, node, idx)) return false;
	if (idx >= this->paths.size()) return false;
	for (i = 0; i < this->paths[idx].size(); ++i)
	{
		size_t c = this->paths[idx][i].centroid;

		if (c >= this->nodes.size())
		{
			out.clear();
			return false;
		}
		out.push_back(this->nodes[c]);
	}
	return true;
}

//Forget marks while keeping the decomposition intact.
void Ctree_centroid::reset_marks()
{
	this->best.assign(this->nodes.size(), centroid_inf);
	this->marked.assign(this->nodes.size(), 0);
	this->marked_count_value = 0;
}

//Activate a node: every centroid on its path learns its distance to it, so
//nearest_marked can combine best[c] + dist(node, c).  Idempotent.
bool Ctree_centroid::mark(const tree_node *node)
{
	size_t idx;
	size_t i;

	if (!centroid_lookup(this->index, node, idx)) return false;
	if (idx >= this->marked.size() || idx >= this->paths.size() || idx >= this->best.size())
	{
		return false;
	}
	if (this->marked[idx] != 0) return true;
	this->marked[idx] = 1;
	++this->marked_count_value;
	for (i = 0; i < this->paths[idx].size(); ++i)
	{
		const Entry &e = this->paths[idx][i];

		if (e.centroid >= this->best.size()) continue;
		if ((long long)e.distance < this->best[e.centroid])
		{
			this->best[e.centroid] = (long long)e.distance;
		}
	}
	return true;
}

//Minimum edge distance from node to any marked node; false when node is
//unknown or nothing is marked, and out_distance is left untouched then.
bool Ctree_centroid::nearest_marked(const tree_node *node, int &out_distance) const
{
	size_t idx;
	size_t i;
	long long best_distance = centroid_inf;

	if (!centroid_lookup(this->index, node, idx)) return false;
	if (this->marked_count_value == 0) return false;
	if (idx >= this->paths.size() || this->best.size() != this->nodes.size()) return false;
	for (i = 0; i < this->paths[idx].size(); ++i)
	{
		const Entry &e = this->paths[idx][i];
		long long b;
		long long candidate;

		if (e.centroid >= this->best.size()) continue;
		b = this->best[e.centroid];
		if (b >= centroid_inf) continue;
		candidate = b + (long long)e.distance;
		if (candidate < best_distance) best_distance = candidate;
	}
	if (best_distance > (long long)INT_MAX) return false;//no usable candidate
	out_distance = (int)best_distance;
	return true;
}

//Full consistency check, iterative throughout:
//  - index map and all per-node arrays hold exactly one entry per node;
//  - the snapshot nodes are exactly the nodes reachable from root_node through
//    the current child links, with no null child, shared node or cycle;
//  - the centroid tree has one root (parent SIZE_MAX, depth 0) and every other
//    node has an existing parent with depth = parent depth + 1;
//  - paths[node] is exactly the root..node centroid chain with the matching
//    depth per position, distance 0 on the final self entry and positive
//    distances before it;
//  - for every centroid c its centroid-tree subtree is connected in the
//    current tree, every branch after removing c has at most half its nodes,
//    and each stored distance equals the real tree distance;
//  - marked flags, marked_count and best[] agree exactly with the marks.
bool Ctree_centroid::validate(std::string *err) const
{
	std::vector<std::vector<size_t> > adj;
	std::vector<std::vector<size_t> > children;
	std::vector<char> seen;
	std::vector<size_t> stack;
	std::vector<size_t> members;
	std::vector<size_t> member_stamp;
	std::vector<int> dist;
	std::vector<size_t> parent;
	std::vector<size_t> sub;
	std::vector<size_t> queue;
	std::vector<long long> expected_best;
	std::map<const tree_node *, size_t>::const_iterator it;
	std::map<const tree_node *, size_t>::const_iterator cit;
	std::map<const tree_node *, size_t>::const_iterator rit;
	size_t n = this->nodes.size();
	size_t root_index;
	size_t i;
	size_t j;
	size_t k;
	size_t reached;
	size_t roots;
	size_t total_marked;
	size_t stamp;
	size_t member_count;
	size_t pos;
	size_t qi;
	int max_depth;

	if (err != nullptr) err->clear();
	if (this->centroid_parent_index.size() != n ||
		this->centroid_depth_value.size() != n ||
		this->paths.size() != n ||
		this->best.size() != n ||
		this->marked.size() != n ||
		this->index.size() != n)
	{
		return centroid_fail(err, "array size mismatch");
	}
	if (n == 0)
	{
		if (this->root_node != nullptr) return centroid_fail(err, "empty snapshot has root");
		if (this->max_depth_value != -1) return centroid_fail(err, "empty snapshot max depth");
		if (this->marked_count_value != 0) return centroid_fail(err, "empty snapshot has marks");
		return true;
	}
	if (this->root_node == nullptr) return centroid_fail(err, "missing root");
	if (this->max_depth_value < 0) return centroid_fail(err, "invalid max depth");

	//Every node pointer must map to its own slot; equal sizes make the map a
	//bijection over the snapshot.
	for (i = 0; i < n; ++i)
	{
		if (this->nodes[i] == nullptr) return centroid_fail(err, "null node", i);
		it = this->index.find(this->nodes[i]);
		if (it == this->index.end() || it->second != i)
		{
			return centroid_fail(err, "index mismatch", i);
		}
	}

	//Rebuild adjacency from current child links and require the reachable set
	//to be exactly the snapshot, without null/shared/cyclic children.
	rit = this->index.find(this->root_node);
	if (rit == this->index.end()) return centroid_fail(err, "root not indexed");
	root_index = rit->second;
	adj.assign(n, std::vector<size_t>());
	seen.assign(n, 0);
	seen[root_index] = 1;
	reached = 1;
	stack.clear();
	stack.push_back(root_index);
	while (!stack.empty())
	{
		size_t u = stack.back();
		tree_node *u_node = this->nodes[u];

		stack.pop_back();
		for (tree_sub_node::const_iterator sub_it = u_node->sub_node.begin();
			sub_it != u_node->sub_node.end(); ++sub_it)
		{
			tree_node *c = (tree_node *)*sub_it;
			size_t v;

			if (c == nullptr) return centroid_fail(err, "null child in tree");
			cit = this->index.find(c);
			if (cit == this->index.end()) return centroid_fail(err, "child outside snapshot");
			v = cit->second;
			if (seen[v]) return centroid_fail(err, "cycle or shared node in tree");
			seen[v] = 1;
			++reached;
			adj[u].push_back(v);
			adj[v].push_back(u);
			stack.push_back(v);
		}
	}
	if (reached != n) return centroid_fail(err, "snapshot node not reachable");

	//Centroid tree: one root at depth 0, every other node points to a real
	//parent one level up.  Decreasing depth along parent links rules out both
	//cycles and detached components.
	children.assign(n, std::vector<size_t>());
	roots = 0;
	max_depth = 0;
	for (i = 0; i < n; ++i)
	{
		size_t p = this->centroid_parent_index[i];
		int d = this->centroid_depth_value[i];

		if (d < 0 || (size_t)d >= n) return centroid_fail(err, "centroid depth range", i);
		if (d > max_depth) max_depth = d;
		if (p == SIZE_MAX)
		{
			++roots;
			if (d != 0) return centroid_fail(err, "centroid root depth", i);
		}
		else
		{
			if (p >= n) return centroid_fail(err, "centroid parent range", i);
			if (p == i) return centroid_fail(err, "centroid parent is self", i);
			if (this->centroid_depth_value[p] != d - 1)
			{
				return centroid_fail(err, "centroid depth mismatch", i);
			}
			children[p].push_back(i);
		}
	}
	if (roots != 1) return centroid_fail(err, "centroid root count");
	if (max_depth != this->max_depth_value) return centroid_fail(err, "max depth mismatch");
	//A centroid component halves at every level, so 2^depth <= n.  This also
	//bounds the total size of all centroid subtrees below to O(n log n).
	if (max_depth >= 63 || ((unsigned long long)1 << max_depth) > (unsigned long long)n)
	{
		return centroid_fail(err, "max depth bound");
	}

	//Each path lists the centroid chain from the root centroid down to the
	//node's own centroid, with matching depths and positive ancestor distances.
	for (i = 0; i < n; ++i)
	{
		const std::vector<Entry> &path = this->paths[i];
		size_t len = path.size();
		size_t cur;

		if (len == 0) return centroid_fail(err, "empty centroid path", i);
		if (len != (size_t)this->centroid_depth_value[i] + 1)
		{
			return centroid_fail(err, "centroid path length", i);
		}
		cur = i;
		for (k = len; k > 0; --k)
		{
			const Entry &e = path[k - 1];

			if (e.centroid >= n) return centroid_fail(err, "path centroid range", i);
			if (e.centroid != cur) return centroid_fail(err, "path ancestor mismatch", i);
			if ((size_t)this->centroid_depth_value[e.centroid] != k - 1)
			{
				return centroid_fail(err, "path depth mismatch", i);
			}
			if (e.distance < 0 || (size_t)e.distance >= n)
			{
				return centroid_fail(err, "path distance range", i);
			}
			if (k == len)
			{
				if (e.distance != 0) return centroid_fail(err, "own centroid distance", i);
			}
			else if (e.distance == 0)
			{
				return centroid_fail(err, "zero ancestor distance", i);
			}
			if (k > 1)
			{
				cur = this->centroid_parent_index[cur];
				if (cur == SIZE_MAX) return centroid_fail(err, "short centroid path", i);
			}
		}
		if (this->centroid_parent_index[cur] != SIZE_MAX)
		{
			return centroid_fail(err, "path root mismatch", i);
		}
	}

	//For every centroid, walk its centroid-tree subtree in the current tree:
	//the subtree must be connected, c must really be a centroid of it, and the
	//stored distances must equal the real ones.  Summed subtree sizes are
	//O(n log n) because the centroid depth is bounded.
	member_stamp.assign(n, 0);
	dist.assign(n, -1);
	parent.assign(n, SIZE_MAX);
	sub.assign(n, 0);
	members.reserve(n);
	queue.reserve(n);
	for (i = 0; i < n; ++i)
	{
		stamp = i + 1;

		members.clear();
		stack.clear();
		stack.push_back(i);
		while (!stack.empty())
		{
			size_t u = stack.back();

			stack.pop_back();
			members.push_back(u);
			member_stamp[u] = stamp;
			for (k = 0; k < children[u].size(); ++k) stack.push_back(children[u][k]);
		}
		member_count = members.size();

		for (j = 0; j < member_count; ++j) dist[members[j]] = -1;
		queue.clear();
		queue.push_back(i);
		dist[i] = 0;
		parent[i] = SIZE_MAX;
		for (qi = 0; qi < queue.size(); ++qi)
		{
			size_t u = queue[qi];

			for (k = 0; k < adj[u].size(); ++k)
			{
				size_t v = adj[u][k];

				if (member_stamp[v] != stamp || dist[v] != -1) continue;
				dist[v] = dist[u] + 1;
				parent[v] = u;
				queue.push_back(v);
			}
		}
		if (queue.size() != member_count)
		{
			return centroid_fail(err, "centroid component disconnected", i);
		}

		pos = (size_t)this->centroid_depth_value[i];
		for (j = 0; j < member_count; ++j)
		{
			size_t q = members[j];
			const std::vector<Entry> &path = this->paths[q];

			if (pos >= path.size()) return centroid_fail(err, "centroid path missing", q);
			if (path[pos].centroid != i) return centroid_fail(err, "centroid membership mismatch", q);
			if (path[pos].distance != dist[q]) return centroid_fail(err, "tree distance mismatch", q);
		}

		//Branch sizes below i come from the BFS tree rooted at i; children
		//always appear after their parent in queue order.
		for (j = 0; j < member_count; ++j) sub[queue[j]] = 1;
		for (j = member_count; j > 0; --j)
		{
			size_t u = queue[j - 1];
			size_t p = parent[u];

			if (p != SIZE_MAX) sub[p] += sub[u];
		}
		for (k = 0; k < adj[i].size(); ++k)
		{
			size_t v = adj[i][k];

			if (member_stamp[v] != stamp) continue;
			if (sub[v] * 2 > member_count)
			{
				return centroid_fail(err, "centroid property violated", i);
			}
		}
	}

	//Marks and best[]: every marked node contributes its distance to each
	//centroid on its path, and best[] must hold exactly those minima.
	total_marked = 0;
	for (i = 0; i < n; ++i)
	{
		if (this->marked[i] != 0 && this->marked[i] != 1)
		{
			return centroid_fail(err, "invalid mark flag", i);
		}
		if (this->marked[i] != 0) ++total_marked;
	}
	if (total_marked != this->marked_count_value) return centroid_fail(err, "marked count mismatch");
	expected_best.assign(n, centroid_inf);
	for (i = 0; i < n; ++i)
	{
		const std::vector<Entry> &path = this->paths[i];

		if (this->marked[i] == 0) continue;
		for (k = 0; k < path.size(); ++k)
		{
			const Entry &e = path[k];

			if ((long long)e.distance < expected_best[e.centroid])
			{
				expected_best[e.centroid] = (long long)e.distance;
			}
		}
	}
	for (i = 0; i < n; ++i)
	{
		if (this->best[i] != expected_best[i])
		{
			return centroid_fail(err, "best distance mismatch", i);
		}
	}
	return true;
}

#ifndef TREE_CENTROID_TEST
#define TREE_CENTROID_TEST 0//1
#endif

#if TREE_CENTROID_TEST
#include <iostream>
int main()
{
	Ctree_centroid centroid;
	tree_node root(1, "root");
	tree_node left(2, "left");
	tree_node right(3, "right");
	int distance = -1;

	root += &left;
	root += &right;
	centroid.build(&root);
	centroid.mark(&left);
	centroid.nearest_marked(&right, distance);
	std::cout << "Ctree_centroid nodes=" << centroid.size() <<
		" depth=" << centroid.max_centroid_depth() <<
		" nearest=" << distance << std::endl;
	return 0;
}
#endif
