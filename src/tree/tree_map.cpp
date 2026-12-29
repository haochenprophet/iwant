#include "tree_map.h"

#include <utility>

namespace n_tree_map {

Ctree_payload_map::Ctree_payload_map()
{
	this->my_init();
}

Ctree_payload_map::Ctree_payload_map(tree_payload_key_cmp cmp, void *ctx)
	: tree(Ctree_payload_map_key_less(cmp, ctx))
{
	this->my_init();
}

Ctree_payload_map::Ctree_payload_map(const Ctree_payload_map &other)
{
	this->my_init();
	this->tree = other.tree;
}

Ctree_payload_map::Ctree_payload_map(Ctree_payload_map &&other)
	: tree(std::move(other.tree))
{
	this->my_init();
}

Ctree_payload_map &Ctree_payload_map::operator = (const Ctree_payload_map &other)
{
	if (this != &other)
	{
		this->tree = other.tree;
	}
	return *this;
}

Ctree_payload_map &Ctree_payload_map::operator = (Ctree_payload_map &&other)
{
	if (this != &other)
	{
		this->tree = std::move(other.tree);
	}
	return *this;
}

Ctree_payload_map::~Ctree_payload_map()
{
}

int Ctree_payload_map::my_init(void *p)
{
	(void)p;
	this->name = "Ctree_payload_map";
	this->alias = "tree_payload_map";
	return 0;
}

tree_payload_key_cmp Ctree_payload_map::key_comparator() const
{
	return this->tree.key_comp().cmp;
}

void *Ctree_payload_map::key_comparator_ctx() const
{
	return this->tree.key_comp().ctx;
}

bool Ctree_payload_map::insert(const tree_payload &key, const tree_payload &value)
{
	return this->tree.insert(key, value);
}

bool Ctree_payload_map::insert(tree_payload &&key, tree_payload &&value)
{
	return this->tree.insert(std::move(key), std::move(value));
}

bool Ctree_payload_map::insert_or_assign(const tree_payload &key, const tree_payload &value)
{
	return this->tree.insert_or_assign(key, value);
}

bool Ctree_payload_map::insert_or_assign(tree_payload &&key, tree_payload &&value)
{
	return this->tree.insert_or_assign(std::move(key), std::move(value));
}

bool Ctree_payload_map::erase(const tree_payload &key)
{
	return this->tree.erase(key);
}

bool Ctree_payload_map::contains(const tree_payload &key) const
{
	return this->tree.contains(key);
}

bool Ctree_payload_map::get_value(const tree_payload &key, tree_payload &out) const
{
	return this->tree.get(key, out);
}

const tree_payload *Ctree_payload_map::find_value(const tree_payload &key) const
{
	return this->tree.find(key);
}

tree_payload *Ctree_payload_map::find_value(const tree_payload &key)
{
	return this->tree.find(key);
}

tree_payload &Ctree_payload_map::operator [] (const tree_payload &key)
{
	return this->tree[key];
}

size_t Ctree_payload_map::count(const tree_payload &key) const
{
	return this->tree.count(key);
}

bool Ctree_payload_map::empty() const
{
	return this->tree.empty();
}

size_t Ctree_payload_map::size() const
{
	return this->tree.size();
}

int Ctree_payload_map::height() const
{
	return this->tree.height();
}

bool Ctree_payload_map::min(tree_payload &key, tree_payload &value) const
{
	return this->tree.min(key, value);
}

bool Ctree_payload_map::max(tree_payload &key, tree_payload &value) const
{
	return this->tree.max(key, value);
}

bool Ctree_payload_map::floor(const tree_payload &key, tree_payload &out_key,
	tree_payload &out_value) const
{
	return this->tree.floor(key, out_key, out_value);
}

bool Ctree_payload_map::ceil(const tree_payload &key, tree_payload &out_key,
	tree_payload &out_value) const
{
	return this->tree.ceil(key, out_key, out_value);
}

bool Ctree_payload_map::predecessor(const tree_payload &key, tree_payload &out_key,
	tree_payload &out_value) const
{
	return this->tree.predecessor(key, out_key, out_value);
}

bool Ctree_payload_map::successor(const tree_payload &key, tree_payload &out_key,
	tree_payload &out_value) const
{
	return this->tree.successor(key, out_key, out_value);
}

bool Ctree_payload_map::kth(size_t k, tree_payload &out_key, tree_payload &out_value) const
{
	return this->tree.kth(k, out_key, out_value);
}

size_t Ctree_payload_map::rank(const tree_payload &key) const
{
	return this->tree.rank(key);
}

Ctree_payload_map::iterator Ctree_payload_map::begin()
{
	return this->tree.begin();
}

Ctree_payload_map::const_iterator Ctree_payload_map::begin() const
{
	return this->tree.begin();
}

Ctree_payload_map::iterator Ctree_payload_map::end()
{
	return this->tree.end();
}

Ctree_payload_map::const_iterator Ctree_payload_map::end() const
{
	return this->tree.end();
}

Ctree_payload_map::const_iterator Ctree_payload_map::cbegin() const
{
	return this->tree.cbegin();
}

Ctree_payload_map::const_iterator Ctree_payload_map::cend() const
{
	return this->tree.cend();
}

Ctree_payload_map::iterator Ctree_payload_map::lower_bound(const tree_payload &key)
{
	return this->tree.lower_bound(key);
}

Ctree_payload_map::const_iterator Ctree_payload_map::lower_bound(const tree_payload &key) const
{
	return this->tree.lower_bound(key);
}

Ctree_payload_map::iterator Ctree_payload_map::upper_bound(const tree_payload &key)
{
	return this->tree.upper_bound(key);
}

Ctree_payload_map::const_iterator Ctree_payload_map::upper_bound(const tree_payload &key) const
{
	return this->tree.upper_bound(key);
}

std::pair<Ctree_payload_map::iterator, Ctree_payload_map::iterator>
Ctree_payload_map::equal_range(const tree_payload &key)
{
	return this->tree.equal_range(key);
}

std::pair<Ctree_payload_map::const_iterator, Ctree_payload_map::const_iterator>
Ctree_payload_map::equal_range(const tree_payload &key) const
{
	return this->tree.equal_range(key);
}

Ctree_payload_map::iterator Ctree_payload_map::find_it(const tree_payload &key)
{
	return this->tree.find_it(key);
}

Ctree_payload_map::const_iterator Ctree_payload_map::find_it(const tree_payload &key) const
{
	return this->tree.find_it(key);
}

std::pair<Ctree_payload_map::iterator, Ctree_payload_map::iterator>
Ctree_payload_map::range(const tree_payload &lo, const tree_payload &hi)
{
	return this->tree.range(lo, hi);
}

std::pair<Ctree_payload_map::const_iterator, Ctree_payload_map::const_iterator>
Ctree_payload_map::range(const tree_payload &lo, const tree_payload &hi) const
{
	return this->tree.range(lo, hi);
}

size_t Ctree_payload_map::range_count(const tree_payload &lo, const tree_payload &hi) const
{
	return this->tree.range_count(lo, hi);
}

Ctree_payload_map::iterator Ctree_payload_map::erase(iterator pos)
{
	return this->tree.erase(pos);
}

Ctree_payload_map::iterator Ctree_payload_map::erase(const_iterator pos)
{
	return this->tree.erase(pos);
}

Ctree_payload_map::iterator Ctree_payload_map::erase(iterator first, iterator last)
{
	return this->tree.erase(first, last);
}

Ctree_payload_map::iterator Ctree_payload_map::erase(const_iterator first, const_iterator last)
{
	return this->tree.erase(first, last);
}

void Ctree_payload_map::inorder(std::vector<std::pair<tree_payload, tree_payload> > &out) const
{
	this->tree.inorder(out);
}

void Ctree_payload_map::inorder_keys(std::vector<tree_payload> &out) const
{
	this->tree.inorder_keys(out);
}

void Ctree_payload_map::inorder_values(std::vector<tree_payload> &out) const
{
	this->tree.inorder_values(out);
}

bool Ctree_payload_map::validate() const
{
	return this->tree.validate();
}

void Ctree_payload_map::clear()
{
	this->tree.clear();
}

} // namespace n_tree_map
