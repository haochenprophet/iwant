#ifndef MATRIX_H
#define MATRIX_H

#include "object/object.h"

#include <vector>

// Static dense-matrix helpers for the algorithm package.
//
// Matrix is a plain row-major container: data[i][j] is row i, column j.  A
// well-formed matrix has non-negative dimensions, data.size() == rows and
// data[i].size() == cols for every row.  Invalid dimensions never throw and
// never index out of range: operations return an empty Matrix (rows == cols
// == 0, data empty) or 0.0 as documented for each method.
namespace n_matrix {

	struct Matrix
	{
		int rows;
		int cols;
		std::vector<std::vector<double>> data;
	};

	class Cmatrix :public Object
	{
	public:
		typedef n_matrix::Matrix Matrix;//same type, also reachable as Cmatrix::Matrix
		Cmatrix();
		~Cmatrix();
		int my_init(void *p=nullptr);
		// n x n unit matrix; empty when n<=0.
		static Matrix identity(int n);
		// Matrix product; empty when a.cols != b.rows or a dimension is invalid.
		static Matrix multiply(const Matrix& a, const Matrix& b);
		// Rows and columns exchanged.
		static Matrix transpose(const Matrix& a);
		// Gaussian elimination with partial pivoting; 0 when non-square or invalid.
		static double determinant(Matrix a);
		// Sum of the main diagonal; 0 when non-square or invalid.
		static double trace(const Matrix& a);
		// a raised to exp by binary exponentiation; empty when non-square,
		// invalid or exp<0, the same size unit matrix when exp==0.
		static Matrix power(Matrix a, int exp);
		// Inner product; 0 when the lengths differ.
		static double dot(const std::vector<double>& a, const std::vector<double>& b);
		// Euclidean norm, 0 for an empty vector.
		static double norm(const std::vector<double>& a);
	};
}

using namespace n_matrix;

#endif
