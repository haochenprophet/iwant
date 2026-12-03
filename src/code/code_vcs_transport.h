#ifndef CODE_VCS_TRANSPORT_H
#define CODE_VCS_TRANSPORT_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"
#include "code_vcs_tree.h"

#include <string>
#include <vector>

#define CODE_VCS_TRANSPORT_MANIFEST "MANIFEST"//bundle file list written by export-bundle
#define CODE_VCS_TRANSPORT_MAX_FILES 100000//manifest download guard
#define CODE_VCS_TRANSPORT_MAX_DEPTH 8//export walk depth guard
#define CODE_VCS_TRANSPORT_TIMEOUT_MS 15000//one http/ftp transaction timeout

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the sub command entries

	//P167: transport options (clone and network fetch). --insecure disables https certificate
	//verification; --user/--password override the ftp login and add an http Basic header.
	struct code_vcs_transport_options
	{
		bool insecure;
		std::string user;
		std::string pass;

		code_vcs_transport_options() : insecure(false) {}
	};

	//Ccode_vcs_transport (P166): the url clone transport of the vcs engine.
	//A repository is published with "vcs export-bundle <dir>", which copies the clone-visible
	//part of <repo>/.code (HEAD, config, packed-refs, refs/**, objects/**, objects.pack,
	//objects.idx) and writes a MANIFEST of the copied relative paths. Serving that directory
	//with any static http(s) or ftp server makes "vcs clone <url> <dir>" work:
	//  1. fetch <url>/MANIFEST (the only directory listing the protocol needs),
	//  2. download every listed file into a temporary .code directory,
	//  3. hand that temporary repository to the local clone protocol (P118/P132), so objects,
	//     refs/heads, HEAD and the work tree are created by exactly the same code path,
	//  4. record remote.origin.url = <url> in the new repository config.
	//The networking itself is not reimplemented here: the uri/http/ftp/socket packages of src/
	//are linked into the validation build and reused (real dns/tcp/tls), so the transport shares
	//their redirect, chunked-body and passive-ftp behavior.
	//missing behavior: no network fetch/push (only clone), no http range/resume, no insecure
	//tls switch (a self-signed https endpoint fails verification), no git dumb/smart http
	//protocol (the bundle layout is ours), and export-bundle refuses a non-empty target dir.
	class Ccode_vcs_transport : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs
		Ccode_vcs_refs *refs;//refs/HEAD layer owned by Ccode_vcs
		Ccode_vcs_tree *tree;//tree/work tree layer owned by Ccode_vcs
	public:
		Ccode_vcs_transport();
		~Ccode_vcs_transport();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_transport); }
	public://sub commands (wrapped by Ccode_vcs::cmd_export_bundle / dispatched from clone)
		int cmd_export_bundle(std::vector<std::string> &args, Ccode_vcs &vcs);
		//cmd_clone_url keeps the "clone <url> <dir>" args shape; Ccode_vcs_remote::cmd_clone
		//delegates the http/https/ftp schemes here before its local path resolution
		int cmd_clone_url(std::vector<std::string> &args, Ccode_vcs &vcs);
		//P168: network fetch. The configured remote url is downloaded as a bundle into a
		//temporary .code repository and imported by the local fetch_import core, so objects,
		//refs/remotes/<name>/*, tags and --prune behave exactly like a local fetch.
		int cmd_fetch_url(const std::string &name, const std::string &url,
			const code_vcs_transport_options &opt, bool sync_tags, bool prune, Ccode_vcs &vcs);
		//download_bundle is the shared read side of clone/fetch: parse the url, fetch MANIFEST
		//and every listed file into <tmp_root>/.code; files = downloaded file count,
		//scheme = http/https/ftp
		int download_bundle(const std::string &source_url, const code_vcs_transport_options &opt,
			const std::string &tmp_root, unsigned long long &files, std::string &scheme);
		//P169: network push of one branch. The remote bundle is downloaded, the local push core
		//(fast-forward / force-with-lease guard, object copy, remote ref write) is applied to the
		//temporary remote repository, then the updated tree is re-uploaded (http PUT / ftp STOR).
		int cmd_push_url(const std::string &name, const std::string &branch, bool force_with_lease,
			const code_vcs_transport_options &opt, const std::string &url, Ccode_vcs &vcs);
		//P170: network push of every local refs/heads/* (--all) or refs/tags/* (--tags) ref:
		//one bundle download, per-ref prepare (non-fast-forward / tag conflict refusals are
		//reported per ref), one bundle write and one upload
		int cmd_push_all_url(const std::string &name, bool push_all, bool push_tags,
			const code_vcs_transport_options &opt, const std::string &url, Ccode_vcs &vcs);
		//write_bundle materializes the clone-visible part of repo_code_dir into out_dir plus
		//MANIFEST (used by export-bundle and by the network push upload)
		int write_bundle(const std::string &repo_code_dir, const std::string &out_dir,
			unsigned long long &files);
		//upload_bundle uploads every bundle file (MANIFEST last) through http PUT / ftp STOR
		int upload_bundle(const std::string &url, const code_vcs_transport_options &opt,
			const std::string &bundle_dir, const std::string &scheme, unsigned long long &uploaded,
			std::string &err);
	};
}

using namespace n_code_vcs;

#endif
