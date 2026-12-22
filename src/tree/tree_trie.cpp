#include "tree_trie.h"

#include <utility>
#include <vector>

Ctree_trie::Node::Node()
{
	this->pass = 0;
	this->end = 0;
}

Ctree_trie::Ctree_trie()
{
	this->root = new Node();
	this->words = 0;
	this->nodes = 1;
	this->my_init();
}

void Ctree_trie::copy_from(const Ctree_trie &other)
{
	std::vector<std::pair<const Node *, Node *> > stack;
	Node *copy;

	this->words = other.words;
	this->nodes = other.nodes;
	this->root = new Node();
	copy = this->root;
	copy->pass = other.root->pass;
	copy->end = other.root->end;
	if (other.root->next.empty()) return;
	stack.push_back(std::make_pair(other.root, copy));
	while (!stack.empty())
	{
		const Node *src = stack.back().first;
		Node *dst = stack.back().second;

		stack.pop_back();
		for (std::map<unsigned char, Node *>::const_iterator it = src->next.begin();
			it != src->next.end(); ++it)
		{
			Node *child = new Node();

			child->pass = it->second->pass;
			child->end = it->second->end;
			dst->next[it->first] = child;
			stack.push_back(std::make_pair(it->second, child));
		}
	}
}

Ctree_trie::Ctree_trie(const Ctree_trie &other)
{
	this->root = nullptr;
	this->words = 0;
	this->nodes = 0;
	this->my_init();
	this->copy_from(other);
}

Ctree_trie &Ctree_trie::operator = (const Ctree_trie &other)
{
	if (this != &other)
	{
		Ctree_trie copy(other);
		Node *fresh;

		this->clear();//releases the old trie and installs an empty root
		fresh = this->root;
		this->root = copy.root;
		copy.root = fresh;
		this->words = copy.words;
		this->nodes = copy.nodes;
	}
	return *this;
}

Ctree_trie::~Ctree_trie()
{
	std::vector<Node *> stack;
	Node *node;
	std::map<unsigned char, Node *>::iterator it;

	if (this->root != nullptr) stack.push_back(this->root);
	while (!stack.empty())
	{
		node = stack.back();
		stack.pop_back();
		for (it = node->next.begin(); it != node->next.end(); ++it)
		{
			if (it->second != nullptr) stack.push_back(it->second);
		}
		delete node;
	}
	this->root = nullptr;
	this->words = 0;
	this->nodes = 0;
}

int Ctree_trie::my_init(void *p)
{
	this->name = "Ctree_trie";
	this->alias = "tree_trie";
	return 0;
}

bool Ctree_trie::insert(const std::string &word)
{
	std::vector<Node *> path;
	std::map<unsigned char, Node *>::iterator it;
	Node *cur;
	Node *child;
	size_t i;

	path.reserve(word.size() + 1);
	cur = this->root;
	path.push_back(cur);
	for (i = 0; i < word.size(); i++)
	{
		unsigned char c = (unsigned char)word[i];
		it = cur->next.find(c);
		if (it == cur->next.end())
		{
			child = new Node();
			cur->next[c] = child;
			this->nodes++;
			cur = child;
		}
		else
		{
			cur = it->second;
		}
		path.push_back(cur);
	}
	if (cur->end > 0) return false;//word already exists; no node was created above
	for (i = 0; i < path.size(); i++) path[i]->pass++;
	cur->end = 1;
	this->words++;
	return true;
}

bool Ctree_trie::contains(const std::string &word) const
{
	const Node *cur = this->root;
	std::map<unsigned char, Node *>::const_iterator it;
	size_t i;

	for (i = 0; i < word.size(); i++)
	{
		it = cur->next.find((unsigned char)word[i]);
		if (it == cur->next.end()) return false;
		cur = it->second;
	}
	return cur->end > 0;
}

bool Ctree_trie::starts_with(const std::string &prefix) const
{
	const Node *cur = this->root;
	std::map<unsigned char, Node *>::const_iterator it;
	size_t i;

	for (i = 0; i < prefix.size(); i++)
	{
		it = cur->next.find((unsigned char)prefix[i]);
		if (it == cur->next.end()) return false;
		cur = it->second;
	}
	if (prefix.empty()) return true;//root always represents the empty prefix
	return cur->pass > 0;//true when at least one word lies under this prefix
}

bool Ctree_trie::erase(const std::string &word)
{
	std::vector<Node *> path;
	std::map<unsigned char, Node *>::iterator it;
	Node *cur;
	Node *parent;
	Node *node;
	size_t i;

	path.reserve(word.size() + 1);
	cur = this->root;
	path.push_back(cur);
	for (i = 0; i < word.size(); i++)
	{
		unsigned char c = (unsigned char)word[i];
		it = cur->next.find(c);
		if (it == cur->next.end()) return false;
		cur = it->second;
		path.push_back(cur);
	}
	if (cur->end == 0) return false;//the path exists but the word does not
	cur->end = 0;
	for (i = 0; i < path.size(); i++) path[i]->pass--;
	this->words--;
	i = path.size() - 1;
	while (i > 0)//cut branches no remaining word passes through; root is kept
	{
		node = path[i];
		if (node->pass != 0) break;
		parent = path[i - 1];
		parent->next.erase((unsigned char)word[i - 1]);
		delete node;
		this->nodes--;
		i--;
	}
	return true;
}

size_t Ctree_trie::count() const
{
	return this->words;
}

size_t Ctree_trie::size() const
{
	return this->count();
}

size_t Ctree_trie::node_count() const
{
	return this->nodes;
}

void Ctree_trie::collect(const std::string &prefix, std::vector<std::string> &out) const
{
	struct Frame
	{
		const Node *node;
		std::map<unsigned char, Node *>::const_iterator it;
	};

	const Node *start = this->root;
	const Node *child;
	Frame frame;
	std::vector<Frame> stack;
	std::string current;
	size_t i;

	current = prefix;
	for (i = 0; i < prefix.size(); i++)
	{
		std::map<unsigned char, Node *>::const_iterator it = start->next.find((unsigned char)prefix[i]);
		if (it == start->next.end())
		{
			start = nullptr;
			break;
		}
		start = it->second;
	}
	if (start == nullptr || start->pass == 0) return;
	if (start->end > 0) out.push_back(current);
	frame.node = start;
	frame.it = start->next.begin();
	stack.push_back(frame);
	while (!stack.empty())//iterative DFS: long words never touch the call stack
	{
		Frame &top = stack.back();
		if (top.it == top.node->next.end())
		{
			stack.pop_back();
			if (!stack.empty()) current.erase(current.size() - 1);
			continue;
		}
		child = top.it->second;
		current.push_back((char)top.it->first);
		++top.it;
		if (child == nullptr)
		{
			current.erase(current.size() - 1);
			continue;
		}
		if (child->end > 0) out.push_back(current);
		frame.node = child;
		frame.it = child->next.begin();
		stack.push_back(frame);
	}
}

void Ctree_trie::clear()
{
	Node *fresh = new Node();//allocate first so failure leaves the old trie intact
	Node *old_root = this->root;
	std::vector<Node *> stack;
	Node *node;
	std::map<unsigned char, Node *>::iterator it;

	this->root = fresh;
	this->words = 0;
	this->nodes = 1;
	if (old_root != nullptr) stack.push_back(old_root);
	while (!stack.empty())//iterative release; safe for 10000-byte words
	{
		node = stack.back();
		stack.pop_back();
		for (it = node->next.begin(); it != node->next.end(); ++it)
		{
			if (it->second != nullptr) stack.push_back(it->second);
		}
		delete node;
	}
}

#ifndef TREE_TRIE_TEST
#define TREE_TRIE_TEST 0//1
#endif

#if TREE_TRIE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
