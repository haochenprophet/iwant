#include "tree_domain.h"

#include <ctype.h>
#include <stdlib.h>

namespace n_tree {

	namespace {

		static std::string td_lower(const std::string &s)
		{
			std::string out = s;
			for (size_t i = 0; i < out.size(); ++i) out[i] = (char)tolower((unsigned char)out[i]);
			return out;
		}

		static bool td_parse_double(const std::string &s, double &out)
		{
			char *end = nullptr;
			double d;
			if (s.empty()) return false;
			d = strtod(s.c_str(), &end);
			if (end == s.c_str() || *end != '\0') return false;
			out = d;
			return true;
		}

		static bool td_parse_ll(const std::string &s, long long &out)
		{
			char *end = nullptr;
			long long n;
			if (s.empty()) return false;
			n = strtoll(s.c_str(), &end, 0);
			if (end == s.c_str() || *end != '\0') return false;
			out = n;
			return true;
		}

		static void td_diag(Ctree &out, const std::string &severity, const std::string &code,
			const std::string &message, int line = 0, int col = 0)
		{
			CtreeDiagnostic d;
			d.severity = severity;
			d.code = code;
			d.message = message;
			d.line = line;
			d.col = col;
			out.diagnostics.push_back(d);
		}

		static void td_validate_attrs(Ctree &out, const std::string &domain, const tree_node *n,
			const std::map<std::string, std::string> &attrs)
		{
			std::string name = (n != nullptr) ? n->name : std::string();
			for (std::map<std::string, std::string>::const_iterator it = attrs.begin(); it != attrs.end(); ++it)
			{
				const std::string &k = it->first;
				const std::string &v = it->second;
				if (domain == "power")
				{
					if (k == "voltage_mv" || k == "current_ma" || k == "power_mw")
					{
						double d;
						if (!td_parse_double(v, d)) td_diag(out, "warning", "invalid-attribute",
							name + ": " + k + " is not numeric: " + v);
					}
				}
				else if (domain == "clock")
				{
					if (k == "frequency_hz" || k == "period_ns" || k == "phase_deg" || k == "duty_pct")
					{
						double d;
						if (!td_parse_double(v, d)) td_diag(out, "warning", "invalid-attribute",
							name + ": " + k + " is not numeric: " + v);
						else if ((k == "frequency_hz" || k == "period_ns") && d <= 0)
							td_diag(out, "warning", "invalid-attribute", name + ": " + k + " must be > 0");
						else if (k == "duty_pct" && (d < 0 || d > 100))
							td_diag(out, "warning", "invalid-attribute", name + ": duty_pct outside 0..100");
					}
				}
				else if (domain == "reset")
				{
					if (k == "polarity")
					{
						std::string p = td_lower(v);
						if (p != "active_low" && p != "active_high" && p != "low" && p != "high" &&
							p != "asserted_low" && p != "asserted_high")
							td_diag(out, "warning", "invalid-attribute", name + ": unknown reset polarity: " + v);
					}
					else if (k == "sequence" || k == "order" || k == "assert_ms" || k == "deassert_ms")
					{
						long long x;
						if (!td_parse_ll(v, x)) td_diag(out, "warning", "invalid-attribute",
							name + ": " + k + " is not an integer: " + v);
					}
				}
				else if (domain == "voltage")
				{
					if (k == "nominal_mv" || k == "min_mv" || k == "max_mv" || k == "ripple_mv")
					{
						double d;
						if (!td_parse_double(v, d)) td_diag(out, "warning", "invalid-attribute",
							name + ": " + k + " is not numeric: " + v);
					}
				}
			}
			if (domain == "voltage" && attrs.count("min_mv") && attrs.count("max_mv"))
			{
				double lo, hi;
				if (td_parse_double(attrs.find("min_mv")->second, lo) &&
					td_parse_double(attrs.find("max_mv")->second, hi) && lo > hi)
					td_diag(out, "warning", "invalid-attribute", name + ": min_mv > max_mv");
			}
		}

		static std::string td_root_kind(const std::string &domain, const CtreeSpec &spec)
		{
			if (!spec.kind.empty() && spec.kind != "Tree" && spec.kind != "DomainTree") return spec.kind;
			if (domain == "power") return "PowerTree";
			if (domain == "clock") return "ClockTree";
			if (domain == "reset") return "ResetTree";
			if (domain == "voltage") return "VoltageTree";
			return "DomainTree";
		}

		static std::string td_default_node_kind(const std::string &domain)
		{
			if (domain == "power") return "PowerDomain";
			if (domain == "clock") return "ClockDomain";
			if (domain == "reset") return "ResetDomain";
			if (domain == "voltage") return "VoltageDomain";
			return "Node";
		}

	}

	Ctree_domain_builder::Ctree_domain_builder()
	{
		this->my_init();
	}

	Ctree_domain_builder::~Ctree_domain_builder()
	{
	}

	int Ctree_domain_builder::my_init(void *p)
	{
		(void)p;
		this->name = "Ctree_domain_builder";
		this->alias = "tree_domain";
		return 0;
	}

	int Ctree_domain_builder::build(Ctree &out, const std::string &domain_in, const CtreeSpec &spec,
		const CtreeBuildOptions &opt)
	{
		std::string domain = td_lower(domain_in);
		std::string err;
		std::string root_kind;
		std::string root_name;
		std::map<std::string, tree_node *> by_key;
		std::map<std::string, std::string> name_to_key;
		tree_node *root;

		this->last_error.clear();
		if (domain == "generic" || domain == "spec" || domain.empty())
		{
			if (!spec.domain.empty()) domain = td_lower(spec.domain);
		}
		if (domain != "power" && domain != "clock" && domain != "reset" && domain != "voltage")
			domain = "generic";
		if (ctree_spec_validate(spec, &err) != 0)
		{
			this->last_error = err;
			return -1;
		}
		root_kind = td_root_kind(domain, spec);
		root_name = !opt.root_name.empty() ? opt.root_name : (spec.name.empty() ? (domain + "_tree") : spec.name);
		out.clear();
		out.kind = root_kind;
		out.name = root_name;
		out.alias = "domain_tree";
		out.attrs = spec.attrs;
		out.attrs["domain"] = domain;
		root = out.create_root(root_kind, root_name, root_name);
		if (root == nullptr) return -1;
		root->set_attr("domain", domain);
		for (std::map<std::string, std::string>::const_iterator it = spec.attrs.begin(); it != spec.attrs.end(); ++it)
			root->set_attr(it->first, it->second);

		for (size_t i = 0; i < spec.nodes.size(); ++i)
		{
			const CtreeSpecNode &sn = spec.nodes[i];
			std::string key = sn.id.empty() ? sn.name : sn.id;
			tree_node *parent = root;
			tree_node *n;
			std::string kind = sn.kind.empty() ? td_default_node_kind(domain) : sn.kind;
			if (!sn.parent.empty())
			{
				std::map<std::string, tree_node *>::const_iterator pit = by_key.find(sn.parent);
				if (pit == by_key.end())
				{
					std::map<std::string, std::string>::const_iterator nit = name_to_key.find(sn.parent);
					if (nit != name_to_key.end()) pit = by_key.find(nit->second);
				}
				if (pit != by_key.end() && pit->second != nullptr) parent = pit->second;
			}
			n = out.create_node(parent, kind, sn.name.empty() ? key : sn.name, sn.value);
			if (n == nullptr) return -1;
			n->type_name = kind;
			n->role = (parent == root) ? "domain" : "child";
			n->set_time(sn.start_time, sn.at_time, sn.end_time);
			n->set_space(sn.x, sn.y, sn.z);
			if (!sn.object_uuid.empty()) n->set_attr("object_uuid", sn.object_uuid);
			n->set_attr("domain", domain);
			for (std::map<std::string, std::string>::const_iterator it = sn.attrs.begin(); it != sn.attrs.end(); ++it)
				n->set_attr(it->first, it->second);
			if (sn.attrs.count("role")) n->role = sn.attrs.find("role")->second;
			td_validate_attrs(out, domain, n, sn.attrs);
			by_key[key] = n;
			if (!sn.name.empty()) name_to_key[sn.name] = key;
		}
		out.attrs["node_count"] = std::to_string((unsigned long long)out.node_count());
		return 0;
	}

	int Ctree_domain_builder::build_power_tree(Ctree &out, const CtreeSpec &spec,
		const CtreeBuildOptions &opt)
	{
		return this->build(out, "power", spec, opt);
	}

	int Ctree_domain_builder::build_clock_tree(Ctree &out, const CtreeSpec &spec,
		const CtreeBuildOptions &opt)
	{
		return this->build(out, "clock", spec, opt);
	}

	int Ctree_domain_builder::build_reset_tree(Ctree &out, const CtreeSpec &spec,
		const CtreeBuildOptions &opt)
	{
		return this->build(out, "reset", spec, opt);
	}

	int Ctree_domain_builder::build_voltage_tree(Ctree &out, const CtreeSpec &spec,
		const CtreeBuildOptions &opt)
	{
		return this->build(out, "voltage", spec, opt);
	}

	int Ctree_domain_builder::build_from_spec(Ctree &out, const CtreeSpec &spec,
		const CtreeBuildOptions &opt)
	{
		return this->build(out, spec.domain.empty() ? "generic" : spec.domain, spec, opt);
	}

}

using namespace n_tree;

#ifndef TREE_DOMAIN_TEST
#define TREE_DOMAIN_TEST 0//1
#endif

#if TREE_DOMAIN_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	return 0;
}
#endif
