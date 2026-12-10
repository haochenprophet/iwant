class selfgen_task : public Object { int id; std::string name; int score(int k) { return this->id + k; } }
