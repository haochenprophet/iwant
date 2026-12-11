#include "matrix.h"

#include <algorithm>
#include <cmath>

namespace n_matrix {

	// A matrix is valid when its dimensions are non-negative and every row has
	// exactly cols entries; only valid matrices are ever indexed.
	static bool matrix_valid(const Matrix& a)
	{
		size_t i;

		if (a.rows < 0 || a.cols < 0) return false;
		if (a.data.size() != (size_t)a.rows) return false;
		for (i = 0; i < a.data.size(); i++)
		{
			if (a.data[i].size() != (size_t)a.cols) return false;
		}
		return true;
	}

	// The empty result used by every matrix-returning operation.
	static Matrix matrix_empty()
	{
		Matrix m;

		m.rows = 0;
		m.cols = 0;
		return m;
	}
}

int Cmatrix::my_init(void *p)
{
	this->name = "Cmatrix";
	this->alias = "matrix";
	return 0;
}

Cmatrix::Cmatrix()
{
	this->my_init();
}

Cmatrix::~Cmatrix()
{
}

Cmatrix::Matrix Cmatrix::identity(int n)
{
	Matrix m = matrix_empty();
	int i;

	if (n <= 0) return m;
	m.rows = n;
	m.cols = n;
	m.data.assign((size_t)n, std::vector<double>((size_t)n, 0.0));
	for (i = 0; i < n; i++) m.data[(size_t)i][(size_t)i] = 1.0;
	return m;
}

Cmatrix::Matrix Cmatrix::multiply(const Matrix& a, const Matrix& b)
{
	Matrix m = matrix_empty();
	int i;
	int j;
	int k;
	double aik;

	if (!matrix_valid(a) || !matrix_valid(b)) return m;
	if (a.cols != b.rows) return m;//inner dimensions differ: no product
	m.rows = a.rows;
	m.cols = b.cols;
	m.data.assign((size_t)a.rows, std::vector<double>((size_t)b.cols, 0.0));
	for (i = 0; i < a.rows; i++)
	{
		for (k = 0; k < a.cols; k++)
		{
			aik = a.data[(size_t)i][(size_t)k];
			if (aik == 0.0) continue;//skip the whole row of b for this k
			for (j = 0; j < b.cols; j++)
			{
				m.data[(size_t)i][(size_t)j] += aik * b.data[(size_t)k][(size_t)j];
			}
		}
	}
	return m;
}

Cmatrix::Matrix Cmatrix::transpose(const Matrix& a)
{
	Matrix m = matrix_empty();
	int i;
	int j;

	if (!matrix_valid(a)) return m;
	m.rows = a.cols;
	m.cols = a.rows;
	m.data.assign((size_t)m.rows, std::vector<double>((size_t)m.cols, 0.0));
	for (i = 0; i < a.rows; i++)
	{
		for (j = 0; j < a.cols; j++)
		{
			m.data[(size_t)j][(size_t)i] = a.data[(size_t)i][(size_t)j];
		}
	}
	return m;
}

double Cmatrix::determinant(Matrix a)
{
	double det = 1.0;
	double max_abs = 0.0;
	double tolerance;
	double pivot;
	double factor;
	double value;
	int i;
	int j;
	int k;
	int pivot_row;

	if (!matrix_valid(a)) return 0.0;
	if (a.rows <= 0 || a.rows != a.cols) return 0.0;//only a non-empty square matrix has a determinant
	for (i = 0; i < a.rows; i++)
	{
		for (j = 0; j < a.cols; j++)
		{
			value = std::fabs(a.data[(size_t)i][(size_t)j]);
			if (value > max_abs) max_abs = value;
		}
	}
	if (max_abs == 0.0) return 0.0;//all zero: singular
	tolerance = max_abs * 1e-12;//scale independent singularity threshold
	for (k = 0; k < a.rows; k++)
	{
		pivot_row = k;
		for (i = k + 1; i < a.rows; i++)
		{
			if (std::fabs(a.data[(size_t)i][(size_t)k]) > std::fabs(a.data[(size_t)pivot_row][(size_t)k]))
			{
				pivot_row = i;
			}
		}
		pivot = a.data[(size_t)pivot_row][(size_t)k];
		if (std::fabs(pivot) <= tolerance) return 0.0;//singular
		if (pivot_row != k)
		{
			std::swap(a.data[(size_t)pivot_row], a.data[(size_t)k]);
			det = -det;
		}
		det *= a.data[(size_t)k][(size_t)k];
		for (i = k + 1; i < a.rows; i++)
		{
			factor = a.data[(size_t)i][(size_t)k] / a.data[(size_t)k][(size_t)k];
			if (factor == 0.0) continue;
			for (j = k + 1; j < a.cols; j++)
			{
				a.data[(size_t)i][(size_t)j] -= factor * a.data[(size_t)k][(size_t)j];
			}
		}
	}
	return det;
}

double Cmatrix::trace(const Matrix& a)
{
	double sum = 0.0;
	int i;

	if (!matrix_valid(a)) return 0.0;
	if (a.rows != a.cols) return 0.0;//only a square matrix has a trace
	for (i = 0; i < a.rows; i++) sum += a.data[(size_t)i][(size_t)i];
	return sum;
}

Cmatrix::Matrix Cmatrix::power(Matrix a, int exp)
{
	Matrix result = matrix_empty();

	if (!matrix_valid(a)) return result;
	if (a.rows != a.cols) return result;//only a square matrix has powers
	if (exp < 0) return result;
	result = identity(a.rows);
	while (exp > 0)//binary exponentiation
	{
		if ((exp & 1) != 0) result = multiply(result, a);
		exp >>= 1;
		if (exp > 0) a = multiply(a, a);
	}
	return result;
}

double Cmatrix::dot(const std::vector<double>& a, const std::vector<double>& b)
{
	double sum = 0.0;
	size_t i;

	if (a.size() != b.size()) return 0.0;
	for (i = 0; i < a.size(); i++) sum += a[i] * b[i];
	return sum;
}

double Cmatrix::norm(const std::vector<double>& a)
{
	double sum = 0.0;
	size_t i;

	for (i = 0; i < a.size(); i++) sum += a[i] * a[i];
	return std::sqrt(sum);
}

#ifndef MATRIX_TEST
#define MATRIX_TEST 0//1
#endif

#if MATRIX_TEST
#include <iostream>
int main()
{
	std::cout << "MATRIX_TEST\n\n";

	return 0;
}
#endif
