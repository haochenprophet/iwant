#include "ml.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <utility>
#include <vector>

int Cml::my_init(void *p)
{
	this->name = "Cml";
	this->alias = "ml";
	return 0;
}

Cml::Cml()
{
	this->my_init();
}

Cml::~Cml()
{
}

//sigmoid:1/(1+exp(-z)),each branch is evaluated where exp() cannot overflow
double Cml::sigmoid(double z)
{
	if (z >= 0.0) return 1.0 / (1.0 + std::exp(-z));

	double e = std::exp(z);

	return e / (1.0 + e);
}

//softmax probability of one class;subtract the max score for numerical stability
double Cml::softmax_prob(const std::vector<double>& scores, int index)
{
	size_t i;
	double max_score, sum;

	if (scores.empty() || index < 0 || (size_t)index >= scores.size()) return 0.0;

	max_score = scores[0];
	for (i = 1; i < scores.size(); i++)
	{
		if (scores[i] > max_score) max_score = scores[i];
	}

	sum = 0.0;
	for (i = 0; i < scores.size(); i++)
	{
		sum += std::exp(scores[i] - max_score);
	}
	if (!(sum > 0.0)) return 0.0;//all -inf or NaN scores

	return std::exp(scores[(size_t)index] - max_score) / sum;
}

//Shannon entropy with natural log;non-positive probabilities are skipped
double Cml::entropy(const std::vector<double>& probs)
{
	size_t i;
	double h = 0.0;

	for (i = 0; i < probs.size(); i++)
	{
		double p = probs[i];

		if (!(p > 0.0)) continue;
		h -= p * std::log(p);
	}
	return h;
}

//Gini impurity:1-sum(p^2)
double Cml::gini(const std::vector<double>& probs)
{
	size_t i;
	double sum_sq = 0.0;

	if (probs.empty()) return 0.0;
	for (i = 0; i < probs.size(); i++)
	{
		sum_sq += probs[i] * probs[i];
	}
	return 1.0 - sum_sq;
}

double Cml::euclidean(const MlPoint& a, const MlPoint& b)
{
	double dx = a.x - b.x;
	double dy = a.y - b.y;

	return std::sqrt(dx * dx + dy * dy);
}

double Cml::manhattan(const MlPoint& a, const MlPoint& b)
{
	return std::fabs(a.x - b.x) + std::fabs(a.y - b.y);
}

//cosine similarity;a size mismatch or a zero vector returns 0
double Cml::cosine(const std::vector<double>& a, const std::vector<double>& b)
{
	size_t i;
	double dot = 0.0, norm_a = 0.0, norm_b = 0.0, value;

	if (a.empty() || a.size() != b.size()) return 0.0;
	for (i = 0; i < a.size(); i++)
	{
		dot += a[i] * b[i];
		norm_a += a[i] * a[i];
		norm_b += b[i] * b[i];
	}
	if (!(norm_a > 0.0) || !(norm_b > 0.0)) return 0.0;

	value = dot / (std::sqrt(norm_a) * std::sqrt(norm_b));
	if (value > 1.0) value = 1.0;
	if (value < -1.0) value = -1.0;
	return value;
}

//k-nearest-neighbour majority vote;a tie in votes returns the smaller label
int Cml::knn_classify(const std::vector<MlPoint>& points, const std::vector<int>& labels,
	const MlPoint& query, int k)
{
	size_t i, kk;
	std::vector<std::pair<double, int> > dist;
	std::map<int, int> votes;
	std::map<int, int>::const_iterator it;
	int best_label, best_count;

	if (points.empty() || labels.size() != points.size() || k <= 0) return -1;

	dist.reserve(points.size());
	for (i = 0; i < points.size(); i++)
	{
		double d = Cml::euclidean(points[i], query);

		if (std::isnan(d)) d = std::numeric_limits<double>::infinity();
		dist.push_back(std::make_pair(d, labels[i]));
	}
	std::sort(dist.begin(), dist.end());//NaN handled above,tie -> smaller label first

	kk = (size_t)k;
	if (kk > dist.size()) kk = dist.size();

	for (i = 0; i < kk; i++) votes[dist[i].second]++;

	it = votes.begin();
	best_label = it->first;
	best_count = it->second;
	for (; it != votes.end(); ++it)
	{
		if (it->second > best_count)//only a strictly bigger count wins,tie keeps smaller label
		{
			best_label = it->first;
			best_count = it->second;
		}
	}
	return best_label;
}

//least-squares slope;fewer than two points or zero x variance returns 0
double Cml::linear_regression_slope(const std::vector<MlPoint>& pts)
{
	size_t i;
	double mean_x = 0.0, mean_y = 0.0, num = 0.0, den = 0.0;

	if (pts.size() < 2) return 0.0;
	for (i = 0; i < pts.size(); i++)
	{
		mean_x += pts[i].x;
		mean_y += pts[i].y;
	}
	mean_x /= (double)pts.size();
	mean_y /= (double)pts.size();

	for (i = 0; i < pts.size(); i++)
	{
		double dx = pts[i].x - mean_x;

		num += dx * (pts[i].y - mean_y);
		den += dx * dx;
	}
	if (!(den > 0.0)) return 0.0;//zero x variance:no unique slope

	return num / den;
}

//least-squares intercept;follows the slope returned by linear_regression_slope()
double Cml::linear_regression_intercept(const std::vector<MlPoint>& pts)
{
	size_t i;
	double mean_x = 0.0, mean_y = 0.0;

	if (pts.empty()) return 0.0;
	for (i = 0; i < pts.size(); i++)
	{
		mean_x += pts[i].x;
		mean_y += pts[i].y;
	}
	mean_x /= (double)pts.size();
	mean_y /= (double)pts.size();

	return mean_y - Cml::linear_regression_slope(pts) * mean_x;
}

//one-dimensional k-means;deterministic quantile initialization,an empty cluster keeps
//its previous center,and the returned labels always match the returned centers
void Cml::kmeans_1d(std::vector<double> values, int k, int iterations,
	std::vector<double>& centers, std::vector<int>& labels)
{
	size_t i, j, n, kk;
	int round, rounds;

	centers.clear();
	labels.clear();
	if (values.empty() || k <= 0) return;

	n = values.size();
	kk = (size_t)k;
	if (kk > n) kk = n;

	std::vector<double> sorted(values);

	std::sort(sorted.begin(), sorted.end());
	centers.resize(kk);
	for (i = 0; i < kk; i++) centers[i] = sorted[i * n / kk];

	std::vector<double> sum(kk, 0.0);
	std::vector<size_t> count(kk, 0);

	labels.assign(n, 0);
	rounds = iterations > 0 ? iterations : 0;
	for (round = 0; round <= rounds; round++)
	{
		if (round > 0)//recompute centers from the previous assignment
		{
			for (j = 0; j < kk; j++)
			{
				sum[j] = 0.0;
				count[j] = 0;
			}
			for (i = 0; i < n; i++)
			{
				size_t c = (size_t)labels[i];

				sum[c] += values[i];
				count[c]++;
			}
			for (j = 0; j < kk; j++)
			{
				if (count[j] > 0) centers[j] = sum[j] / (double)count[j];
			}
		}

		for (i = 0; i < n; i++)//assign each value to its nearest center (tie -> lower index)
		{
			size_t best = 0;
			double best_dist = std::fabs(values[i] - centers[0]);

			for (j = 1; j < kk; j++)
			{
				double d = std::fabs(values[i] - centers[j]);

				if (d < best_dist)
				{
					best = j;
					best_dist = d;
				}
			}
			labels[i] = (int)best;
		}
	}
}

//single perceptron update;label uses -1/+1 (a 0 label keeps the 0/1 convention)
int Cml::perceptron_step(double w1, double w2, double b, double x1, double x2, int label,
	double lr, double& nw1, double& nw2, double& nb)
{
	double score = w1 * x1 + w2 * x2 + b;

	nw1 = w1;
	nw2 = w2;
	nb = b;
	if (label == 0)
	{
		if (score <= 0.0) return 0;//predicted 0 is correct
		nw1 = w1 - lr * x1;
		nw2 = w2 - lr * x2;
		nb = b - lr;
		return 1;
	}
	if ((double)label * score > 0.0) return 0;//already on the correct side

	nw1 = w1 + lr * (double)label * x1;
	nw2 = w2 + lr * (double)label * x2;
	nb = b + lr * (double)label;
	return 1;
}

#ifndef ML_TEST
#define ML_TEST 0//1
#endif

#if ML_TEST
#include <cstdio>

static int ml_test_pass = 0;
static int ml_test_fail = 0;

static void ml_test_check(const char *name, bool ok)
{
	if (ok)
	{
		ml_test_pass++;
		printf("PASS %s\n", name);
	}
	else
	{
		ml_test_fail++;
		printf("FAIL %s\n", name);
	}
}

static bool ml_test_near(double a, double b, double eps = 1e-9)
{
	return std::fabs(a - b) <= eps;
}

int main(int argc, char *argv[])
{
	std::vector<double> centers;
	std::vector<int> labels, pt_labels;
	std::vector<MlPoint> pts;
	std::vector<double> values;
	double w1, w2, b;

	(void)argc;
	(void)argv;

	ml_test_check("sigmoid", ml_test_near(Cml::sigmoid(0.0), 0.5));
	ml_test_check("sigmoid stable", Cml::sigmoid(1000.0) == 1.0 && Cml::sigmoid(-1000.0) == 0.0);
	ml_test_check("softmax", ml_test_near(Cml::softmax_prob(std::vector<double>{1.0, 1.0}, 0), 0.5));
	ml_test_check("softmax stable", ml_test_near(Cml::softmax_prob(std::vector<double>{1000.0, 1000.0}, 1), 0.5));
	ml_test_check("softmax invalid", Cml::softmax_prob(std::vector<double>(), 0) == 0.0 &&
		Cml::softmax_prob(std::vector<double>{1.0, 2.0}, 2) == 0.0 &&
		Cml::softmax_prob(std::vector<double>{1.0, 2.0}, -1) == 0.0);
	ml_test_check("entropy", ml_test_near(Cml::entropy(std::vector<double>{0.5, 0.5}), std::log(2.0)));
	ml_test_check("entropy skip", ml_test_near(Cml::entropy(std::vector<double>{1.0, 0.0, -1.0}), 0.0));
	ml_test_check("entropy empty", Cml::entropy(std::vector<double>()) == 0.0);
	ml_test_check("gini", ml_test_near(Cml::gini(std::vector<double>{0.5, 0.5}), 0.5));
	ml_test_check("gini empty", Cml::gini(std::vector<double>()) == 0.0);
	ml_test_check("euclidean", ml_test_near(Cml::euclidean(Cml::MlPoint{0, 0}, Cml::MlPoint{3, 4}), 5.0));
	ml_test_check("manhattan", ml_test_near(Cml::manhattan(Cml::MlPoint{0, 0}, Cml::MlPoint{3, 4}), 7.0));
	ml_test_check("cosine", ml_test_near(Cml::cosine(std::vector<double>{1, 0}, std::vector<double>{1, 0}), 1.0));
	ml_test_check("cosine zero", Cml::cosine(std::vector<double>{0, 0}, std::vector<double>{1, 2}) == 0.0);
	ml_test_check("cosine mismatch", Cml::cosine(std::vector<double>{1, 0}, std::vector<double>{1}) == 0.0);

	pts.push_back(Cml::MlPoint{0, 0});
	pt_labels.push_back(1);
	pts.push_back(Cml::MlPoint{1, 1});
	pt_labels.push_back(1);
	pts.push_back(Cml::MlPoint{9, 9});
	pt_labels.push_back(2);
	pts.push_back(Cml::MlPoint{8, 8});
	pt_labels.push_back(2);
	ml_test_check("knn", Cml::knn_classify(pts, pt_labels, Cml::MlPoint{0.5, 0.5}, 2) == 1);
	ml_test_check("knn tie", Cml::knn_classify(std::vector<Cml::MlPoint>{Cml::MlPoint{-1, 0}, Cml::MlPoint{1, 0}},
		std::vector<int>{5, 2}, Cml::MlPoint{0, 0}, 2) == 2);
	ml_test_check("knn invalid", Cml::knn_classify(std::vector<Cml::MlPoint>(), std::vector<int>(),
		Cml::MlPoint{0, 0}, 2) == -1 && Cml::knn_classify(std::vector<Cml::MlPoint>{Cml::MlPoint{0, 0}},
		std::vector<int>{1}, Cml::MlPoint{0, 0}, 0) == -1);

	pts.clear();
	pts.push_back(Cml::MlPoint{1, 2});
	pts.push_back(Cml::MlPoint{2, 4});
	pts.push_back(Cml::MlPoint{3, 6});
	ml_test_check("linear_regression", ml_test_near(Cml::linear_regression_slope(pts), 2.0) &&
		ml_test_near(Cml::linear_regression_intercept(pts), 0.0));
	ml_test_check("linear_regression flat", ml_test_near(Cml::linear_regression_slope(
		std::vector<Cml::MlPoint>{Cml::MlPoint{2, 1}, Cml::MlPoint{2, 3}}), 0.0));
	ml_test_check("linear_regression empty", Cml::linear_regression_slope(std::vector<Cml::MlPoint>()) == 0.0 &&
		Cml::linear_regression_intercept(std::vector<Cml::MlPoint>()) == 0.0);

	values.push_back(1.0);
	values.push_back(1.2);
	values.push_back(5.0);
	values.push_back(5.2);
	Cml::kmeans_1d(values, 2, 20, centers, labels);
	ml_test_check("kmeans_1d", centers.size() == 2 && labels.size() == 4 &&
		labels[0] == 0 && labels[3] == 1);
	ml_test_check("kmeans centers", ml_test_near(centers[0], 1.1) && ml_test_near(centers[1], 5.1));
	centers.push_back(0.0);
	labels.push_back(0);
	Cml::kmeans_1d(std::vector<double>(), 2, 5, centers, labels);
	ml_test_check("kmeans empty", centers.empty() && labels.empty());
	Cml::kmeans_1d(values, 0, 5, centers, labels);
	ml_test_check("kmeans k<=0", centers.empty() && labels.empty());

	w1 = 0.0;
	w2 = 0.0;
	b = 0.0;
	ml_test_check("perceptron_step", Cml::perceptron_step(0, 0, 0, 1, 0, 1, 0.1, w1, w2, b) == 1 &&
		ml_test_near(w1, 0.1) && ml_test_near(b, 0.1));
	ml_test_check("perceptron no update", Cml::perceptron_step(1, 1, 0, 1, 1, 1, 0.1, w1, w2, b) == 0 &&
		ml_test_near(w1, 1.0) && ml_test_near(b, 0.0));
	ml_test_check("perceptron -1", Cml::perceptron_step(1, 1, 0, 1, 1, -1, 0.1, w1, w2, b) == 1 &&
		ml_test_near(w1, 0.9) && ml_test_near(b, -0.1));
	ml_test_check("ml init", Cml().name == "Cml" && Cml().alias == "ml");

	printf("ML_TEST pass=%d fail=%d\n", ml_test_pass, ml_test_fail);
	return ml_test_fail == 0 ? 0 : 1;
}
#endif
