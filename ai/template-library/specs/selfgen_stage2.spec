class selfgen_time : public Object { long long tick; long long advance(long long delta) { this->tick += delta; return this->tick; } }
