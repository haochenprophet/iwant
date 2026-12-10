#ifndef IWANT_H
#define IWANT_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_iwant {
	// One correct/incorrect increment in the (time, space) coordinate system.
	struct IwPoint
	{
		std::string time;
		std::string space;
		std::string resource;
		std::string task;
		std::string action;
		std::string data;
		std::string algorithm;
		std::string function;
		double weight;
		bool correct;
		IwPoint() : weight(1.0), correct(true) {}
	};

	class Ciwant :public Object
	{
	public:
		std::vector<IwPoint> integral_path;//accumulated (verified) increments
		double total_integral;
		int verified;
		int iterations;
	public:
		Ciwant();
		~Ciwant();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Ciwant); }

		// Correct increments enter the integral; incorrect ones are recorded but
		// contribute zero (the correctness filter of the theory).
		int accumulate(const IwPoint &point);
		// Re-check one accumulated point and recompute the integral.
		int verify(size_t index, bool ok);
		double integral() const;
		// Self-iteration: run n rounds, each round adds one correct increment.
		int iterate(int rounds);
		void reset();
		std::string summary() const;
	};

	void iwant_add_objects(Object *p);
}

using namespace n_iwant;

#endif
