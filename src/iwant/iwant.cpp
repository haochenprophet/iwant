#include "iwant.h"
#include "iwant_g_code.i"
#include <cstdio>
#include <cstdio>

int Ciwant::my_init(void *p)
{
	this->name = "Ciwant";
	this->alias = "iwant";
	return 0;
}

Ciwant::Ciwant()
{
	this->my_init();
	this->total_integral = 0.0;
	this->verified = 0;
	this->iterations = 0;
}

Ciwant::~Ciwant()
{

}

int Ciwant::accumulate(const IwPoint &point)
{
	this->integral_path.push_back(point);
	if (!point.correct) return 0;
	this->total_integral += point.weight;
	++this->verified;
	return 1;
}

int Ciwant::verify(size_t index, bool ok)
{
	if (index >= this->integral_path.size()) return -1;
	this->integral_path[index].correct = ok;
	this->total_integral = 0.0;
	this->verified = 0;
	for (size_t i = 0; i < this->integral_path.size(); ++i)
	{
		if (!this->integral_path[i].correct) continue;
		this->total_integral += this->integral_path[i].weight;
		++this->verified;
	}
	return this->integral_path[index].correct ? 1 : 0;
}

double Ciwant::integral() const
{
	return this->total_integral;
}

int Ciwant::iterate(int rounds)
{
	int added = 0;

	if (rounds < 0) return -1;
	for (int i = 0; i < rounds; ++i)
	{
		IwPoint p;

		p.time = std::to_string((long long)i);
		p.space = "round";
		p.resource = "selfgen";
		p.task = "iterate";
		p.action = "accumulate";
		p.data = "point";
		p.algorithm = "integral";
		p.function = "Ciwant::iterate";
		p.weight = 1.0;
		p.correct = true;
		added += this->accumulate(p);
	}
	this->iterations += rounds;
	return added;
}

void Ciwant::reset()
{
	this->integral_path.clear();
	this->total_integral = 0.0;
	this->verified = 0;
	this->iterations = 0;
}

std::string Ciwant::summary() const
{
	char buf[256];

	snprintf(buf, sizeof(buf), "iwant: points=%d integral=%.2f verified=%d iterations=%d",
		(int)this->integral_path.size(), this->total_integral, this->verified, this->iterations);
	return std::string(buf);
}
