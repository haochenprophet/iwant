#ifndef ML_H
#define ML_H

#include "object/object.h"

#include <vector>
#include <cmath>

namespace n_ml {
	class Cml :public Object
	{
	public:
		struct MlPoint//a two-dimensional point for the distance and regression helpers
		{
			double x;
			double y;
		};
	public:
		Cml();
		~Cml();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Cml); }
	public:
		static double sigmoid(double z);
		static double softmax_prob(const std::vector<double>& scores, int index);//stable softmax(score-max)
		static double entropy(const std::vector<double>& probs);//natural log, p<=0 skipped
		static double gini(const std::vector<double>& probs);
		static double euclidean(const MlPoint& a, const MlPoint& b);
		static double manhattan(const MlPoint& a, const MlPoint& b);
		static double cosine(const std::vector<double>& a, const std::vector<double>& b);//zero vector -> 0
		static int knn_classify(const std::vector<MlPoint>& points, const std::vector<int>& labels,
			const MlPoint& query, int k);//majority vote, tie -> smaller label
		static double linear_regression_slope(const std::vector<MlPoint>& pts);//least squares, zero variance -> 0
		static double linear_regression_intercept(const std::vector<MlPoint>& pts);
		static void kmeans_1d(std::vector<double> values, int k, int iterations,
			std::vector<double>& centers, std::vector<int>& labels);//1-D k-means, empty input -> clear
		static int perceptron_step(double w1, double w2, double b, double x1, double x2, int label,
			double lr, double& nw1, double& nw2, double& nb);//1: updated 0: not updated
	};

	typedef Cml::MlPoint MlPoint;//also reachable as n_ml::MlPoint
}

using namespace n_ml;

#endif
