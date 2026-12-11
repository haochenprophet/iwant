#include "statistics.h"

#include <algorithm>
#include <cmath>

namespace n_statistics {

Cstatistics::Cstatistics()
{
	this->my_init();
}

Cstatistics::~Cstatistics()
{
}

int Cstatistics::my_init(void *p)
{
	(void)p;
	this->name = "Cstatistics";
	this->alias = "statistics";
	return 0;
}

//arithmetic mean; an empty vector returns 0
double Cstatistics::mean(const std::vector<double>& v)
{
	double sum = 0.0;
	size_t i, count = v.size();

	if (count == 0) return 0.0;
	for (i = 0; i < count; i++) sum += v[i];
	return sum / (double)count;
}

//median; an empty vector returns 0
double Cstatistics::median(std::vector<double> v)
{
	size_t count = v.size(), middle;

	if (count == 0) return 0.0;
	std::sort(v.begin(), v.end());
	middle = count / 2;
	if (count % 2 != 0) return v[middle];
	return (v[middle - 1] + v[middle]) / 2.0;
}

//population variance (divide by count); an empty vector returns 0
double Cstatistics::variance(const std::vector<double>& v)
{
	double average, sum = 0.0;
	size_t i, count = v.size();

	if (count == 0) return 0.0;
	average = Cstatistics::mean(v);
	for (i = 0; i < count; i++) sum += (v[i] - average) * (v[i] - average);
	return sum / (double)count;
}

//population standard deviation; an empty vector returns 0
double Cstatistics::stddev(const std::vector<double>& v)
{
	return std::sqrt(Cstatistics::variance(v));
}

//p is clamped to [0,1]; linear interpolation between the two nearest samples
double Cstatistics::percentile(std::vector<double> v, double p)
{
	double position, fraction;
	size_t count = v.size(), lower, upper;

	if (count == 0) return 0.0;
	if (!(p >= 0.0)) p = 0.0;//also catches NaN
	if (p > 1.0) p = 1.0;
	std::sort(v.begin(), v.end());
	position = p * (double)(count - 1);
	lower = (size_t)position;
	fraction = position - (double)lower;
	upper = (lower + 1 < count) ? (lower + 1) : lower;
	return v[lower] * (1.0 - fraction) + v[upper] * fraction;
}

//smallest sample; an empty vector returns 0
double Cstatistics::minimum(const std::vector<double>& v)
{
	double result;
	size_t i, count = v.size();

	if (count == 0) return 0.0;
	result = v[0];
	for (i = 1; i < count; i++)
	{
		if (v[i] < result) result = v[i];
	}
	return result;
}

//largest sample; an empty vector returns 0
double Cstatistics::maximum(const std::vector<double>& v)
{
	double result;
	size_t i, count = v.size();

	if (count == 0) return 0.0;
	result = v[0];
	for (i = 1; i < count; i++)
	{
		if (v[i] > result) result = v[i];
	}
	return result;
}

//population covariance over the common prefix; unequal lengths use min(x.size(),y.size())
double Cstatistics::covariance(const std::vector<double>& x, const std::vector<double>& y)
{
	double average_x = 0.0, average_y = 0.0, sum = 0.0;
	size_t i, count = x.size() < y.size() ? x.size() : y.size();

	if (count == 0) return 0.0;
	for (i = 0; i < count; i++)
	{
		average_x += x[i];
		average_y += y[i];
	}
	average_x /= (double)count;
	average_y /= (double)count;
	for (i = 0; i < count; i++) sum += (x[i] - average_x) * (y[i] - average_y);
	return sum / (double)count;
}

//Pearson correlation over the common prefix; a zero variance returns 0
double Cstatistics::correlation(const std::vector<double>& x, const std::vector<double>& y)
{
	double average_x = 0.0, average_y = 0.0;
	double covariance_value = 0.0, variance_x = 0.0, variance_y = 0.0;
	double stddev_x, stddev_y;
	size_t i, count = x.size() < y.size() ? x.size() : y.size();

	if (count < 2) return 0.0;//one sample has zero variance
	for (i = 0; i < count; i++)
	{
		average_x += x[i];
		average_y += y[i];
	}
	average_x /= (double)count;
	average_y /= (double)count;
	for (i = 0; i < count; i++)
	{
		covariance_value += (x[i] - average_x) * (y[i] - average_y);
		variance_x += (x[i] - average_x) * (x[i] - average_x);
		variance_y += (y[i] - average_y) * (y[i] - average_y);
	}
	stddev_x = std::sqrt(variance_x / (double)count);
	stddev_y = std::sqrt(variance_y / (double)count);
	if (stddev_x == 0.0 || stddev_y == 0.0) return 0.0;
	return covariance_value / (double)count / (stddev_x * stddev_y);
}

//how many standard deviations value is away from the mean; a zero stddev returns 0
double Cstatistics::zscore(double value, const std::vector<double>& v)
{
	double average, deviation;

	if (v.empty()) return 0.0;
	average = Cstatistics::mean(v);
	deviation = Cstatistics::stddev(v);
	if (deviation == 0.0) return 0.0;
	return (value - average) / deviation;
}

}

#ifndef STATISTICS_TEST
#define STATISTICS_TEST 0//1
#endif

#if STATISTICS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
