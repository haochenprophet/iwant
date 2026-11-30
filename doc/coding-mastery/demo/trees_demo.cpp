// trees_demo.cpp — 编译原理/数据结构/图论/线代掌握度的可执行自证（C++17）
// 编译：zig c++ -std=c++17 -O1 -o trees_demo.exe trees_demo.cpp
// 运行：trees_demo.exe
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <numeric>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace ds {

// ---------- 1. AVL tree (balanced BST, rotations + height invariants) ----------
class AvlTree
{
public:
	struct Node
	{
		int key;
		int height;
		int size;
		Node *left;
		Node *right;
		explicit Node(int k) : key(k), height(1), size(1), left(nullptr), right(nullptr) {}
	};

	Node *root = nullptr;

	~AvlTree() { destroy(root); }

	void insert(int key) { root = insert(root, key); }
	bool contains(int key) const
	{
		const Node *p = root;
		while (p)
		{
			if (key == p->key) return true;
			p = key < p->key ? p->left : p->right;
		}
		return false;
	}
	int height() const { return h(root); }
	int size() const { return sz(root); }
	std::vector<int> inorder() const
	{
		std::vector<int> out;
		inorder(root, out);
		return out;
	}
	bool balanced() const { return balanced(root); }

private:
	static int h(const Node *n) { return n ? n->height : 0; }
	static int sz(const Node *n) { return n ? n->size : 0; }
	static void fix(Node *n)
	{
		n->height = 1 + std::max(h(n->left), h(n->right));
		n->size = 1 + sz(n->left) + sz(n->right);
	}
	static Node *rotateRight(Node *y)
	{
		Node *x = y->left;
		Node *t2 = x->right;
		x->right = y;
		y->left = t2;
		fix(y);
		fix(x);
		return x;
	}
	static Node *rotateLeft(Node *x)
	{
		Node *y = x->right;
		Node *t2 = y->left;
		y->left = x;
		x->right = t2;
		fix(x);
		fix(y);
		return y;
	}
	static int balance(const Node *n) { return n ? h(n->left) - h(n->right) : 0; }
	static Node *insert(Node *n, int key)
	{
		if (!n) return new Node(key);
		if (key < n->key) n->left = insert(n->left, key);
		else if (key > n->key) n->right = insert(n->right, key);
		else return n;
		fix(n);
		int b = balance(n);
		if (b > 1 && key < n->left->key) return rotateRight(n);
		if (b < -1 && key > n->right->key) return rotateLeft(n);
		if (b > 1 && key > n->left->key)
		{
			n->left = rotateLeft(n->left);
			return rotateRight(n);
		}
		if (b < -1 && key < n->right->key)
		{
			n->right = rotateRight(n->right);
			return rotateLeft(n);
		}
		return n;
	}
	static void inorder(const Node *n, std::vector<int> &out)
	{
		if (!n) return;
		inorder(n->left, out);
		out.push_back(n->key);
		inorder(n->right, out);
	}
	static bool balanced(const Node *n)
	{
		if (!n) return true;
		if (std::abs(balance(n)) > 1) return false;
		return balanced(n->left) && balanced(n->right);
	}
	static void destroy(Node *n)
	{
		if (!n) return;
		destroy(n->left);
		destroy(n->right);
		delete n;
	}
};

// ---------- 2. Segment tree (range sum, point add) ----------
class SegTree
{
public:
	explicit SegTree(const std::vector<int> &a) : n(static_cast<int>(a.size())), tree(4 * a.size() + 4, 0)
	{
		build(1, 0, n - 1, a);
	}
	long long query(int l, int r) const { return query(1, 0, n - 1, l, r); }
	void add(int idx, int delta) { add(1, 0, n - 1, idx, delta); }

private:
	int n;
	std::vector<long long> tree;
	void build(int node, int l, int r, const std::vector<int> &a)
	{
		if (l == r)
		{
			tree[node] = a[l];
			return;
		}
		int m = (l + r) / 2;
		build(node * 2, l, m, a);
		build(node * 2 + 1, m + 1, r, a);
		tree[node] = tree[node * 2] + tree[node * 2 + 1];
	}
	void add(int node, int l, int r, int idx, int delta)
	{
		if (l == r)
		{
			tree[node] += delta;
			return;
		}
		int m = (l + r) / 2;
		if (idx <= m) add(node * 2, l, m, idx, delta);
		else add(node * 2 + 1, m + 1, r, idx, delta);
		tree[node] = tree[node * 2] + tree[node * 2 + 1];
	}
	long long query(int node, int l, int r, int ql, int qr) const
	{
		if (ql <= l && r <= qr) return tree[node];
		int m = (l + r) / 2;
		long long sum = 0;
		if (ql <= m) sum += query(node * 2, l, m, ql, qr);
		if (qr > m) sum += query(node * 2 + 1, m + 1, r, ql, qr);
		return sum;
	}
};

// ---------- 3. Fenwick tree (prefix sums) ----------
class Fenwick
{
public:
	explicit Fenwick(int n) : n(n), bit(n + 1, 0) {}
	void add(int i, long long v)
	{
		for (++i; i <= n; i += i & -i) bit[i] += v;
	}
	long long prefix(int i) const
	{
		long long s = 0;
		for (++i; i > 0; i -= i & -i) s += bit[i];
		return s;
	}

private:
	int n;
	std::vector<long long> bit;
};

// ---------- 4. Graph: Dijkstra + Kahn topological sort ----------
struct Edge { int to; int w; };
using Graph = std::vector<std::vector<Edge>>;

std::vector<int> dijkstra(const Graph &g, int src)
{
	const int INF = 1e9;
	std::vector<int> dist(g.size(), INF);
	using P = std::pair<int, int>;
	std::priority_queue<P, std::vector<P>, std::greater<P>> pq;
	dist[src] = 0;
	pq.push({0, src});
	while (!pq.empty())
	{
		auto [d, u] = pq.top();
		pq.pop();
		if (d != dist[u]) continue;
		for (const Edge &e : g[u])
			if (dist[e.to] > d + e.w)
			{
				dist[e.to] = d + e.w;
				pq.push({dist[e.to], e.to});
			}
	}
	return dist;
}

std::vector<int> topoSort(const Graph &g)
{
	std::vector<int> indeg(g.size(), 0);
	for (const auto &adj : g)
		for (const Edge &e : adj) ++indeg[e.to];
	std::queue<int> q;
	for (size_t i = 0; i < g.size(); ++i) if (indeg[i] == 0) q.push(static_cast<int>(i));
	std::vector<int> order;
	while (!q.empty())
	{
		int u = q.front();
		q.pop();
		order.push_back(u);
		for (const Edge &e : g[u])
			if (--indeg[e.to] == 0) q.push(e.to);
	}
	return order.size() == g.size() ? order : std::vector<int>{};
}

// ---------- 5. Matrix (linear algebra basic) ----------
using Matrix = std::vector<std::vector<double>>;

Matrix multiply(const Matrix &a, const Matrix &b)
{
	Matrix c(a.size(), std::vector<double>(b[0].size(), 0.0));
	for (size_t i = 0; i < a.size(); ++i)
		for (size_t k = 0; k < b.size(); ++k)
			if (a[i][k] != 0.0)
				for (size_t j = 0; j < b[0].size(); ++j)
					c[i][j] += a[i][k] * b[k][j];
	return c;
}

double trace(const Matrix &a)
{
	double s = 0;
	for (size_t i = 0; i < a.size(); ++i) s += a[i][i];
	return s;
}

} // namespace ds

// ---------- 6. Pratt parser: expression -> value (compiler front-end taste) ----------
namespace expr {

class Parser
{
public:
	explicit Parser(std::string src) : s(std::move(src)), pos(0) {}
	double parse()
	{
		double v = expression(0);
		skip();
		if (pos != s.size()) throw std::runtime_error("trailing input at " + std::to_string(pos));
		return v;
	}

private:
	std::string s;
	size_t pos;

	void skip()
	{
		while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) ++pos;
	}
	bool eat(char c)
	{
		skip();
		if (pos < s.size() && s[pos] == c)
		{
			++pos;
			return true;
		}
		return false;
	}
	static int precedence(char op)
	{
		switch (op)
		{
		case '+': case '-': return 10;
		case '*': case '/': return 20;
		case '^': return 30;
		default: return -1;
		}
	}
	static bool rightAssoc(char op) { return op == '^'; }
	double expression(int min_prec)
	{
		double lhs = primary();
		for (;;)
		{
			skip();
			if (pos >= s.size()) break;
			char op = s[pos];
			int prec = precedence(op);
			if (prec < min_prec) break;
			++pos;
			double rhs = expression(rightAssoc(op) ? prec : prec + 1);
			lhs = apply(op, lhs, rhs);
		}
		return lhs;
	}
	double primary()
	{
		skip();
		if (eat('('))
		{
			double v = expression(0);
			if (!eat(')')) throw std::runtime_error("expected ')'");
			return v;
		}
		if (eat('-')) return -primary();
		size_t start = pos;
		while (pos < s.size() && (std::isdigit(static_cast<unsigned char>(s[pos])) || s[pos] == '.')) ++pos;
		if (start == pos) throw std::runtime_error("expected number at " + std::to_string(start));
		return std::stod(s.substr(start, pos - start));
	}
	static double apply(char op, double a, double b)
	{
		switch (op)
		{
		case '+': return a + b;
		case '-': return a - b;
		case '*': return a * b;
		case '/': return a / b;
		case '^': return std::pow(a, b);
		default: throw std::runtime_error("bad operator");
		}
	}
};

} // namespace expr

// ---------- tests ----------
static int g_pass = 0;
static void check(bool cond, const char *name)
{
	if (!cond)
	{
		std::cerr << "FAIL " << name << "\n";
		std::exit(1);
	}
	++g_pass;
	std::cout << "PASS " << name << "\n";
}

int main()
{
	// AVL: 1000 个乱序插入，中序必须有序、高度 O(log n)、平衡因子合法
	ds::AvlTree avl;
	std::vector<int> keys;
	for (int i = 0; i < 1000; ++i) keys.push_back((i * 37) % 1000);
	for (int k : keys) avl.insert(k);
	std::vector<int> in = avl.inorder();
	check(in.size() == 1000, "avl.size");
	check(std::is_sorted(in.begin(), in.end()), "avl.inorder.sorted");
	check(avl.balanced(), "avl.balanced");
	check(avl.height() <= 20, "avl.height<=20");
	check(avl.contains(500) && !avl.contains(1001), "avl.contains");

	// Segment tree vs brute force
	std::vector<int> arr{5, 1, 4, 2, 3, 9, 7};
	ds::SegTree seg(arr);
	check(seg.query(0, 6) == 31, "seg.full");
	check(seg.query(2, 5) == 18, "seg.range");
	seg.add(3, 10);
	check(seg.query(0, 6) == 41, "seg.add");

	// Fenwick prefix
	ds::Fenwick fw(5);
	for (int i = 0; i < 5; ++i) fw.add(i, i + 1);
	check(fw.prefix(4) == 15, "fenwick.all");
	check(fw.prefix(2) == 6, "fenwick.first3");

	// Graph
	ds::Graph g(5);
	g[0].push_back({1, 4});
	g[0].push_back({2, 1});
	g[2].push_back({1, 2});
	g[1].push_back({3, 1});
	g[2].push_back({3, 5});
	g[3].push_back({4, 3});
	std::vector<int> dist = ds::dijkstra(g, 0);
	check(dist[0] == 0 && dist[1] == 3 && dist[2] == 1 && dist[3] == 4 && dist[4] == 7, "dijkstra");
	std::vector<int> topo = ds::topoSort(g);
	check(!topo.empty() && topo.front() == 0, "topo");

	// Matrix
	ds::Matrix a{{1, 2}, {3, 4}};
	ds::Matrix b{{5, 6}, {7, 8}};
	ds::Matrix c = ds::multiply(a, b);
	check(c[0][0] == 19 && c[1][1] == 50, "matrix.multiply");
	check(ds::trace(a) == 5, "matrix.trace");

	// Pratt parser: precedence, parentheses, right-assoc power, unary minus
	check(std::abs(expr::Parser("1+2*3").parse() - 7.0) < 1e-9, "parser.precedence");
	check(std::abs(expr::Parser("(1+2)*3").parse() - 9.0) < 1e-9, "parser.paren");
	check(std::abs(expr::Parser("2^3^2").parse() - 512.0) < 1e-9, "parser.right_assoc");
	check(std::abs(expr::Parser("-3+5").parse() - 2.0) < 1e-9, "parser.unary");

	std::cout << "ALL PASS checks=" << g_pass << "\n";
	return 0;
}
