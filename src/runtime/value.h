#ifndef RUNTIME_VALUE_H
#define RUNTIME_VALUE_H

#include <string>
#include <vector>
#include <map>
#include <stddef.h>

namespace n_runtime {

	//Cvalue: interpreter runtime value (dynamic type + owned payload).
	//Helper class, not an Object: values are copied on every expression evaluation,
	//so they stay POD-like (same boundary as CodeToken/CodeNode in src/code).
	enum class ValueKind
	{
		none = 0,
		boolean,
		integer,
		real,
		string,
		array,
		object,
	};

	class Cvalue
	{
	public:
		ValueKind kind;
		bool b;
		long long i;
		double d;
		std::string s;
		std::vector<Cvalue> items;
		std::map<std::string, Cvalue> fields;
	public:
		Cvalue();
		~Cvalue();

		static Cvalue make_none();
		static Cvalue make_bool(bool v);
		static Cvalue make_int(long long v);
		static Cvalue make_real(double v);
		static Cvalue make_string(const std::string &v);
		static Cvalue make_array();
		static Cvalue make_object();

		bool is_none() const;
		bool is_number() const;
		bool as_bool() const;
		long long as_int() const;
		double as_real() const;
		std::string as_string() const;
		size_t size() const;

		const char *type_name() const;
		std::string to_string() const;
		void clear();
	};
}

using namespace n_runtime;

#endif
