// class_gen: command-line driver for the Cclass template_spec generator.
// Usage: class_gen <spec_file...>   (writes <class>.h/.cpp into the cwd)
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <sstream>

#include "class/class.h"

static std::string read_text(const char *path)
{
	std::ifstream in(path, std::ios::binary);
	std::string out;

	if (!in.is_open()) return out;
	out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
	return out;
}

int main(int argc, char *argv[])
{
	int fail = 0;

	if (argc < 2)
	{
		printf("usage: class_gen <spec_file...>\n");
		return 1;
	}
	for (int i = 1; i < argc; ++i)
	{
		std::string spec = read_text(argv[i]);

		if (spec.empty())
		{
			printf("error: cannot read %s\n", argv[i]);
			++fail;
			continue;
		}
		{
			Cclass c;

			if (c.create_spec(spec.c_str()) != 0)
			{
				printf("error: invalid spec %s\n", argv[i]);
				++fail;
				continue;
			}
			c.write_spec_files();
			printf("generated=%s.%s/%s.cpp\n", c.class_name.c_str(), "h", c.class_name.c_str());
		}
	}
	return fail ? 1 : 0;
}