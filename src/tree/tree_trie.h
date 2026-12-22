#ifndef TREE_TRIE_H
#define TREE_TRIE_H

#include "object/object.h"

#include <map>
#include <string>
#include <vector>

namespace n_tree_trie {

	// Prefix tree over byte strings; supports empty string as a valid word.
	// Each node stores pass count (words through node) and end count (words
	// ending at node), so count()/starts_with()/erase() are straightforward.
	class Ctree_trie :public Object
	{
	public:
		Ctree_trie();
		Ctree_trie(const Ctree_trie &other);
		Ctree_trie &operator = (const Ctree_trie &other);
		~Ctree_trie();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_trie); }

		// Returns true when a new word is added; false when it already exists.
		bool insert(const std::string &word);
		bool contains(const std::string &word) const;
		// Empty prefix is always true (the root exists); otherwise true when at
		// least one stored word begins with prefix.
		bool starts_with(const std::string &prefix) const;
		bool erase(const std::string &word);
		size_t count() const;      // distinct words
		size_t size() const;       // alias of count()
		size_t node_count() const; // trie nodes, including root
		// Append all words with prefix to out in lexicographic byte order.
		void collect(const std::string &prefix, std::vector<std::string> &out) const;
		void clear();
	private:
		struct Node
		{
			size_t pass;
			size_t end;
			std::map<unsigned char, Node *> next;
			Node();
		};
		Node *root;
		size_t words;
		size_t nodes;
		void copy_from(const Ctree_trie &other);
	};
}

using namespace n_tree_trie;

#endif
