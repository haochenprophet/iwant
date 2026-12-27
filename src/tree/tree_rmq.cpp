#include "tree_rmq.h"

#include <map>
#include <utility>
#include <vector>

namespace n_tree_rmq {

	int Ctree_rmq::my_init(void *p)
	{
		this->name = "Ctree_rmq";
		this->alias = "tree_rmq";
		return 0;
	}

	Ctree_rmq::Ctree_rmq()
	{
		this->root_node = nullptr;
		this->max_depth_value = -1;
		this->my_init();
	}

	//Construct an index for root; same contract as build().
	Ctree_rmq::Ctree_rmq(tree_node *root)
	{
		this->root_node = nullptr;
		this->max_depth_value = -1;
		this->my_init();
		this->build(root);
	}

	//The index only owns its vectors/map, never the caller's tree_node objects.
	Ctree_rmq::~Ctree_rmq()
	{
		this->clear();
	}

	//Drop every derived array; nodes stay alive and the object may be rebuilt.
	void Ctree_rmq::clear()
	{
		this->root_node = nullptr;
		this->max_depth_value = -1;
		this->nodes.clear();
		this->depth_value.clear();
		this->euler_nodes.clear();
		this->euler_depth.clear();
		this->first.clear();
		this->lg.clear();
		this->st.clear();
		this->index.clear();
	}

	//Build the node/depth arrays, the 2n-1 Euler tour and the sparse table in
	//one iterative pass over child links.  The walk does not look at parent
	//pointers (a stale parent link cannot mislead or break it) and never
	//recurses, so a 100k-deep chain does not touch the call stack.
	//
	//A frame keeps the node, its node index and the next child iterator.
	//tree_sub_node is a std::list, so the child cursor is an iterator instead
	//of an integer index; this keeps a star O(n) rather than O(n^2).
	//
	//Any null child, shared node or back edge means the reachable structure is
	//not a tree: the partial index is cleared and build returns false.
	bool Ctree_rmq::build(tree_node *root)
	{
		struct Frame
		{
			tree_node *node;
			size_t node_index;
			tree_sub_node::const_iterator next;
		};
		std::vector<Frame> stack;
		size_t m;
		size_t layers;
		size_t i;
		size_t k;

		this->clear();
		if (root == nullptr) return true;

		//Pre-order indexing: the root is node 0 and each child receives its
		//index before it is pushed, so index/depth/first stay in sync.
		this->root_node = root;
		this->nodes.push_back(root);
		this->depth_value.push_back(0);
		this->index[root] = 0;
		this->first.push_back(0);
		this->euler_nodes.push_back(root);
		this->euler_depth.push_back(0);
		this->max_depth_value = 0;
		{
			Frame f;

			f.node = root;
			f.node_index = 0;
			f.next = root->sub_node.begin();
			stack.push_back(f);
		}
		//Euler tour of length 2n-1: append a node on first visit and append its
		//parent again whenever one of the node's child subtrees finishes.
		while (!stack.empty())
		{
			Frame &top = stack.back();
			tree_node *c;
			size_t child_index;
			int child_depth;

			if (top.next == top.node->sub_node.end())
			{
				//Subtree finished: pop it and record the parent on the way back
				//up.  The root has no parent, so its pop adds no Euler entry.
				stack.pop_back();
				if (!stack.empty())
				{
					Frame &parent = stack.back();

					this->euler_nodes.push_back(parent.node);
					this->euler_depth.push_back(this->depth_value[parent.node_index]);
				}
				continue;
			}
			c = (tree_node *)*top.next;
			++top.next;
			if (c == nullptr || this->index.count(c) != 0)
			{
				//Null child, second appearance of a node, or an edge back to an
				//already indexed ancestor: reject and leave an empty index.
				this->clear();
				return false;
			}
			child_index = this->nodes.size();
			child_depth = this->depth_value[top.node_index] + 1;
			this->index[c] = child_index;
			this->nodes.push_back(c);
			this->depth_value.push_back(child_depth);
			if (child_depth > this->max_depth_value) this->max_depth_value = child_depth;
			this->first.push_back(this->euler_nodes.size());
			this->euler_nodes.push_back(c);
			this->euler_depth.push_back(child_depth);
			{
				Frame f;

				f.node = c;
				f.node_index = child_index;
				f.next = c->sub_node.begin();
				stack.push_back(f);
			}
		}

		//Sparse table over Euler positions: st[k][i] is the position of the
		//minimum euler_depth in [i, i+2^k-1].  Row k has m-2^k+1 entries, so
		//the loop never reads outside the previous row.  n=1 gives m=1 and a
		//single row.
		m = this->euler_nodes.size();
		this->lg.assign(m + 1, 0);
		for (i = 2; i <= m; ++i) this->lg[i] = this->lg[i / 2] + 1;
		layers = this->lg[m] + 1;
		this->st.assign(layers, std::vector<size_t>());
		this->st[0].resize(m);
		for (i = 0; i < m; ++i) this->st[0][i] = i;
		for (k = 1; k < layers; ++k)
		{
			size_t half = (size_t)1 << (k - 1);
			size_t count = m - (half << 1) + 1;
			std::vector<size_t> &row = this->st[k];
			const std::vector<size_t> &prev = this->st[k - 1];

			row.resize(count);
			for (i = 0; i < count; ++i)
			{
				//Ties keep the left position (either side is a valid minimum).
				size_t p1 = prev[i];
				size_t p2 = prev[i + half];

				row[i] = (this->euler_depth[p2] < this->euler_depth[p1]) ? p2 : p1;
			}
		}
		return true;
	}

	bool Ctree_rmq::contains(const tree_node *node) const
	{
		if (node == nullptr) return false;
		return this->index.count(node) != 0;
	}

	int Ctree_rmq::depth(const tree_node *node) const
	{
		std::map<const tree_node *, size_t>::const_iterator it;

		if (node == nullptr) return -1;
		it = this->index.find(node);
		if (it == this->index.end()) return -1;
		return this->depth_value[it->second];
	}

	//The LCA of a and b is the shallowest node between their first Euler
	//occurrences; two overlapping sparse-table blocks cover [l,r] in O(1).
	tree_node *Ctree_rmq::lca(const tree_node *a, const tree_node *b) const
	{
		std::map<const tree_node *, size_t>::const_iterator ia;
		std::map<const tree_node *, size_t>::const_iterator ib;
		size_t l;
		size_t r;
		size_t len;
		size_t k;
		size_t p1;
		size_t p2;
		size_t pos;

		if (a == nullptr || b == nullptr) return nullptr;
		ia = this->index.find(a);
		ib = this->index.find(b);
		if (ia == this->index.end() || ib == this->index.end()) return nullptr;
		l = this->first[ia->second];
		r = this->first[ib->second];
		if (l > r) std::swap(l, r);
		len = r - l + 1;
		k = this->lg[len];
		p1 = this->st[k][l];
		p2 = this->st[k][r - ((size_t)1 << k) + 1];
		pos = (this->euler_depth[p2] < this->euler_depth[p1]) ? p2 : p1;
		return this->euler_nodes[pos];
	}

	int Ctree_rmq::distance(const tree_node *a, const tree_node *b) const
	{
		tree_node *l;
		int da;
		int db;

		if (a == nullptr || b == nullptr) return -1;
		l = this->lca(a, b);
		if (l == nullptr) return -1;
		da = this->depth(a);
		db = this->depth(b);
		if (da < 0 || db < 0) return -1;
		return da + db - 2 * this->depth(l);
	}

	//Copy the Euler node sequence (length 2n-1); out is cleared first and an
	//empty index reports false with an empty vector.
	bool Ctree_rmq::euler(std::vector<tree_node *> &out) const
	{
		out.clear();
		if (this->euler_nodes.empty()) return false;
		out.assign(this->euler_nodes.begin(), this->euler_nodes.end());
		return true;
	}
}

#ifndef TREE_RMQ_TEST
#define TREE_RMQ_TEST 0//1
#endif

#if TREE_RMQ_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_RMQ_TEST\n\n";

	return 0;
}
#endif
