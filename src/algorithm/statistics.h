#ifndef STATISTICS_H
#define STATISTICS_H

#include <stddef.h>
#include <vector>

#include "object/object.h"

namespace n_statistics {
	class Cstatistics :public Object
	{
	public:
		Cstatistics();
		~Cstatistics();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Cstatistics); }
	public:
		static double mean(const std::vector<double>& v);
		static double median(std::vector<double> v);
		static double variance(const std::vector<double>& v);
		static double stddev(const std::vector<double>& v);
		static double percentile(std::vector<double> v, double p);
		static double minimum(const std::vector<double>& v);
		static double maximum(const std::vector<double>& v);
		static double covariance(const std::vector<double>& x, const std::vector<double>& y);
		static double correlation(const std::vector<double>& x, const std::vector<double>& y);
		static double zscore(double value, const std::vector<double>& v);
	};
}

using namespace n_statistics;

#endif
