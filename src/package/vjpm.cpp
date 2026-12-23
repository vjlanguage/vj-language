/**
 * @file vjpm.cpp
 * @brief VJ Package Manager CLI
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * Stage 9 ownership warning: this is a dedicated auxiliary tool entrypoint,
 * not the canonical shipped release-line CLI. For `vj` or `release-*`
 * behavior, check the VJ Language C++ source-layer root cause in src/main.cpp first;
 * only edit this file when the package-manager tool contract itself is the
 * broken surface.
 * Edit-frozen for shipped `vj` / `release-*` behavior: do not patch release-line
 * CLI behavior here unless the package-manager tool contract itself is the
 * broken surface.
 * 
 * Command-line interface for the VJ package manager.
 * 
 * Usage:
 *   vjpm init              Initialize a new project
 *   vjpm install           Install staged packages or resolve a v1 workspace
 *   vjpm add <pkg>         Add a dependency from an existing staged/manual source
 *   vjpm add -D <pkg>      Add a dev dependency from an existing staged/manual source
 *   vjpm remove <pkg>      Remove a dependency
 *   vjpm update [pkg]      Update dependencies
 *   vjpm list              List installed packages
 *   vjpm run <script>      Run a package script
 *   vjpm outdated          Check for outdated packages
 *   vjpm audit             Check for security vulnerabilities
 *   vjpm cache clean       Clean the package cache
 */

#include "../utils/vj_alloc.hpp"
#include "vj/package.hpp"
#include "vj/arena.hpp"

#include <cstdio>
#include <cstdlib>
#include "vj/platform.hpp"
#include <cstring>
#include "vj/version.hpp"
#include "registry_https.hpp"

#define VJPM_REGISTRY_ENV "VJPM_REGISTRY"
#define VJPM_ARTIFACT_ORIGIN_ENV "VJPM_ARTIFACT_ORIGIN"

static constexpr const char* K_SHIPPED_VJ_OWNED_PUBLIC_REGISTRY_ENDPOINT = "UNASSIGNED";
static constexpr const char* K_SHIPPED_VJ_OWNED_PUBLIC_REGISTRY_ENVIRONMENT = "UNASSIGNED";

static void print_usage(void) { // NOLINT(readability-function-size): CLI help text is kept as one complete surface.
    printf("VJ Package Manager %s\n\n", VJ_RELEASE_TAG);
    printf("Usage: vjpm <command> [options]\n\n");
    printf("Commands (Stage 9 tier):\n");
    printf("  init              [Beta]         Initialize a new project (creates vj.json)\n");
    printf("  install, i        [Beta]         Install legacy packages or resolve a v1 workspace path graph\n");
    printf("  add <package>     [Beta]         Add and install a dependency from staged vj_packages/ or VJPM_REGISTRY\n");
    printf("  remove <package>  [Beta]         Remove a dependency; does not run package scripts\n");
    printf("  update [package]  [experimental] Update dependencies only; does not run package scripts\n");
    printf("  list, ls          [Beta]         List installed packages; read-only, no package scripts\n");
    printf("  run <script>      [experimental] Run a package script\n");
    printf("  outdated          [experimental] Check for outdated packages; no package scripts\n");
    printf("  audit             [experimental] Check for security vulnerabilities; no package scripts\n");
    printf("  cache clean       [experimental] Clean the package cache; no package scripts\n");
    printf("  help              Show this help message\n");
    printf("\nStage 9 support-tier note:\n");
    printf("  No current vjpm command is GA; the shipped command surface remains Beta/experimental only.\n");
    printf("  vjpm is bundled with the VJ release for local package and workspace installation.\n");
    printf("  Exact-version HTTPS registry installation requires an explicit registry and trusted artifact origin.\n");
    printf("  Third-party publishing is not supported yet.\n");
    printf("  Final Stage 9 GA decision: public onboarding stays on the release bundle path, and the first\n");
    printf("  shipped public package-distribution lane may be an explicit npm-style transition path.\n");
    printf("  A VJ-owned public registry remains later ecosystem work, not a first-GA requirement.\n");
    printf("  The first GA release keeps public onboarding on the release bundle path.\n");
    printf("  Without a shipped public package-distribution lane, this package-manager lane remains a Beta/manual source contract,\n");
    printf("  and it does not by itself close the GA distribution gate.\n");
    printf("  Without a shipped public package-distribution lane, GA package-distribution onboarding remains blocked;\n");
    printf("  Local package and workspace commands remain Beta or experimental.\n");
    printf("\nPublic publication and discovery surfaces still not shipped at Stage 9:\n");
    printf("  publish remains limited to the focused VJPM_REGISTRY=file://... validation lane,\n");
    printf("  not a shipped default-onboarding or public package-distribution command.\n");
    printf("  Shipped VJ-owned public registry endpoint: %s\n",
           K_SHIPPED_VJ_OWNED_PUBLIC_REGISTRY_ENDPOINT);
    printf("  Shipped VJ-owned public registry environment: %s\n",
           K_SHIPPED_VJ_OWNED_PUBLIC_REGISTRY_ENVIRONMENT);
    printf("  These `UNASSIGNED` VJ-owned public registry placeholders are reserved only for a future\n");
    printf("  VJ-owned public registry lane; an npm-style first-GA package-distribution lane does not\n");
    printf("  fulfill or rewrite them.\n");
    printf("  search, info, login, config\n");
    printf("  publish is classified as a Beta-only placeholder until a shipped public package-distribution lane exists and\n");
    printf("  the shipped package-distribution proof lane closes on the same Stage 9 owner path.\n");
    printf("  search/info are classified as Beta-only placeholders until a shipped public\n");
    printf("  registry and real CLI dispatch exist together on the same Stage 9 proof lane.\n");
    printf("  global package installation via -g/--global\n");
    printf("  registry/private-package CLI flows that depend on those commands\n");
    printf("  private/authenticated registry login, token, or credential recovery workflows\n");
    printf("\nOptions:\n");
    printf("  -D, --dev         Add as dev dependency (with 'add')\n");
    printf("  --production      Only install production dependencies\n");
    printf("  --frozen          Require existing vj.lock and do not rewrite it\n");
    printf("  -y, --yes         Skip prompts (use defaults)\n");
    printf("  -v, --version     Show version\n");
    printf("\nEnvironment:\n");
    printf("  %s  file:// local source or an explicit HTTPS registry origin\n",
           VJPM_REGISTRY_ENV);
    printf("  %s  Trusted HTTPS origin for registry artifact redirects\n",
           VJPM_ARTIFACT_ORIGIN_ENV);
    printf("                  HTTPS installs require exact versions and a matching VJ release and target.\n");
    printf("\nStage 9 install source contract:\n");
    printf("  Legacy unversioned manifests install from vj_packages/<name> or a configured\n");
    printf("  %s=file://... source. Their locks record vj_packages/<name>.\n", VJPM_REGISTRY_ENV);
    printf("  A v1 workspace root can run install or install --frozen with declared members\n");
    printf("  and relative {\"path\": \"...\"} dependencies between those members.\n");
    printf("  Workspace install writes one root vj.lock and does not copy member packages.\n");
    printf("  Workspace dependencies must point to listed members and match their package names.\n");
    printf("  add, update, remove, list, and package scripts are not workspace commands.\n");
    printf("  Standalone path dependencies and workspace registry dependencies are not supported.\n");
    printf("  Standalone exact-version HTTPS dependencies install as source-free checked packages.\n");
    printf("  No authenticated remote/private package-source CLI path is shipped.\n");
    printf("  Older development vjpm versions wrote v1 lock versions without prerelease/build\n");
    printf("  suffixes. For those locks, back up or remove vj.lock, run ordinary install with\n");
    printf("  the package sources available, review the regenerated lock, then run install --frozen.\n");
    printf("  No shipped auth input is wired into vjpm yet: login/token/credential workflows stay\n");
    printf("  future work until the real CLI dispatches and verifies private registry auth.\n");
    printf("  Missing dependencies fail closed; vjpm does not synthesize placeholder packages.\n");
    printf("  Unsupported VJPM_REGISTRY schemes fail closed. HTTPS redirects stay within\n");
    printf("  VJPM_ARTIFACT_ORIGIN and frozen installs replay each locked registry artifact URL.\n");
    printf("\nStage 9 stdlib package API SemVer contract:\n");
    printf("  Compatibility is measured at the exported package API boundary: public package names,\n");
    printf("  exported functions/types, required package entrypoints, and documented observable behavior.\n");
    printf("  MAJOR: breaking that public API boundary in a published stdlib package.\n");
    printf("  MINOR: backward-compatible exported API additions.\n");
    printf("  PATCH: compatible behavior, fix, or documentation updates that preserve the exported API shape.\n");
    printf("\nStage 9 manifest/lockfile schema SemVer contract:\n");
    printf("  Compatibility is measured at the shipped on-disk package-manager schema boundary: vj.json\n");
    printf("  field names/meanings used by the current CLI, dependency/devDependency/script object shapes,\n");
    printf("  and the vj.lock lockfile_version plus package entry fields name/version/source/dependencies/integrity.\n");
    printf("  MAJOR: rename/remove/change meaning of those existing schema fields, or require a new schema\n");
    printf("  shape that the current shipped parser/writer cannot read as the same contract.\n");
    printf("  MINOR: additive optional schema fields that older Stage 9 parsers safely ignore while the\n");
    printf("  existing field meanings and accepted files stay compatible.\n");
    printf("  PATCH: compatible parser/writer fixes, formatting normalization, or docs clarifications that\n");
    printf("  preserve the accepted schema and field meanings above.\n");
    printf("\nStage 9 CLI flag/exit-code/behavior SemVer contract:\n");
    printf("  Compatibility is measured at the shipped vjpm command boundary: documented command names,\n");
    printf("  documented aliases and global flags, success-vs-error exit code class, and the documented\n");
    printf("  observable behavior/output contract for each shipped Beta or experimental command.\n");
    printf("  MAJOR: remove/rename a documented command, alias, or flag; invert success/failure exit code\n");
    printf("  class; or break a documented command behavior/output contract without same-change demotion.\n");
    printf("  MINOR: add a backward-compatible command, alias, or flag, or extend command output/behavior\n");
    printf("  in a documented way that preserves existing success/error meaning.\n");
    printf("  PATCH: compatible fixes or wording clarifications that preserve documented flags, exit-code\n");
    printf("  class, and observable command behavior.\n");
    printf("\nStage 9 script dispatch contract:\n");
    printf("  Automatic lifecycle hooks are limited to the install path only: vjpm install, and\n");
    printf("  vjpm add because it saves the manifest and then delegates to install.\n");
    printf("  Other scripts run only when explicitly invoked with vjpm run <script>; remove/update/list/\n");
    printf("  outdated/audit/cache clean do not auto-dispatch package scripts or extra lifecycle stages.\n");
    printf("  outdated/audit/cache clean are shipped experimental maintenance commands: they are\n");
    printf("  real CLI dispatch today, but broader registry freshness, security, and cache policy remain provisional.\n");
    printf("\nExamples:\n");
    printf("  vjpm init                                # Create a new project\n");
    printf("  vjpm add demo-pkg@1.2.3                  # Add a dependency that already exists in a staged/manual source\n");
    printf("  vjpm add -D demo-dev-tool@0.4.0          # Add a dev dependency from the same shipped source contract\n");
    printf("  VJPM_REGISTRY=file:///tmp/vj-registry \\\n");
    printf("    vjpm install                           # Install from the configured file-backed registry\n");
    printf("  vjpm install                             # Install legacy staged packages or resolve a v1 workspace\n");
    printf("  vjpm run test                # Run test script\n");
}

static void print_version(void) {
    printf("vjpm %s\n", VJ_RELEASE_TAG);
}

static const char* apply_registry_env(VJPackageManagerConfig* config,
                                      VJRegistryConfig* registry_config) {
    if (!config || !registry_config) {
        return nullptr;
    }

    const char* registry_url = vj_platform_getenv(VJPM_REGISTRY_ENV);
    if (!registry_url || registry_url[0] == '\0') {
        return nullptr;
    }

    if (strncmp(registry_url, "file://", 7) != 0 && !vj_registry_https_origin(registry_url)) {
        return "VJPM_REGISTRY must be file://... or an HTTPS origin";
    }

    memset(registry_config, 0, sizeof(*registry_config));
    registry_config->url = registry_url;
    if (strncmp(registry_url, "https://", 8) == 0) {
        const char* artifact_origin = vj_platform_getenv(VJPM_ARTIFACT_ORIGIN_ENV);
        if (!artifact_origin || !vj_registry_https_origin(artifact_origin)) {
            return "VJPM_ARTIFACT_ORIGIN must name the trusted HTTPS OSS origin";
        }
        registry_config->artifact_origin = artifact_origin;
    }
    registry_config->use_cache = true;
    config->registries = registry_config;
    config->registry_count = 1;
    return nullptr;
}

static int cmd_init(VJPackageManager* pm, int argc, char** argv) {
    bool interactive = true;
    
    // Check for -y flag
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-y") == 0 || strcmp(argv[i], "--yes") == 0) {
            interactive = false;
            break;
        }
    }

    VJPackageInitResult const initialized = pm_init(pm, interactive);
    if (!initialized.value) {
        fprintf(stderr, "Error: %s\n",
                initialized.message ? initialized.message : pm_get_error(pm));
        return 1;
    }
    
    return 0;
}

static int cmd_install(VJPackageManager* pm, int argc, char** argv) {
    (void)argc;
    (void)argv;
    
    VJPackageInstallResult const installed = pm_install(pm);
    if (!installed.value) {
        fprintf(stderr, "Error: %s\n",
                installed.message ? installed.message : pm_get_error(pm));
        return 1;
    }
    
    return 0;
}

static int cmd_add(VJPackageManager* pm, int argc, char** argv) {
    if (argc < 1) {
        fprintf(stderr, "Error: Package name required\n");
        fprintf(stderr, "Usage: vjpm add <package> [version]\n");
        return 1;
    }
    
    bool is_dev = false;
    const char* package_name = nullptr;
    const char* version_constraint = nullptr;
    char* mutable_package_name = nullptr;
    
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-D") == 0 || strcmp(argv[i], "--dev") == 0) {
            is_dev = true;
        } else if (!package_name) {
            mutable_package_name = vj_heap_strdup(argv[i]);
            if (!mutable_package_name) {
                fprintf(stderr, "Error: Out of memory\n");
                return 1;
            }
            package_name = mutable_package_name;
            
            // Check for @version syntax: package@^1.0.0
            char* at_sign = strchr(mutable_package_name, '@');
            if (at_sign && at_sign != package_name) {
                *at_sign = '\0';
                version_constraint = at_sign + 1;
            }
        } else if (!version_constraint) {
            version_constraint = argv[i];
        }
    }
    
    if (!package_name) {
        fprintf(stderr, "Error: Package name required\n");
        return 1;
    }
    
    VJPackageAddResult const added = pm_add(pm, package_name, version_constraint, is_dev);
    if (!added.value) {
        fprintf(stderr, "Error: %s\n", added.message ? added.message : pm_get_error(pm));
        vj_heap_free(mutable_package_name);
        return 1;
    }
    
    vj_heap_free(mutable_package_name);
    return 0;
}

static int cmd_remove(VJPackageManager* pm, int argc, char** argv) {
    if (argc < 1) {
        fprintf(stderr, "Error: Package name required\n");
        fprintf(stderr, "Usage: vjpm remove <package>\n");
        return 1;
    }
    
    VJPackageRemoveResult const removed = pm_remove(pm, argv[0]);
    if (!removed.value) {
        fprintf(stderr, "Error: %s\n", removed.message ? removed.message : pm_get_error(pm));
        return 1;
    }
    
    return 0;
}

static int cmd_list(VJPackageManager* pm, int argc, char** argv) {
    (void)argc;
    (void)argv;
    
    VJPackageListResult const listed = pm_list(pm);
    if (!listed.value) {
        fprintf(stderr, "Error: %s\n", listed.message ? listed.message : pm_get_error(pm));
        return 1;
    }
    return 0;
}

static int cmd_run(VJPackageManager* pm, int argc, char** argv) {
    if (argc < 1) {
        fprintf(stderr, "Error: Script name required\n");
        fprintf(stderr, "Usage: vjpm run <script>\n");
        return 1;
    }

    VJPackageRunResult const ran = pm_run(pm, argv[0]);
    if (!ran.value && ran.error != VJPackageRunError::EXECUTION_FAILED) {
        fprintf(stderr, "Error: %s\n", ran.message ? ran.message : pm_get_error(pm));
        return 1;
    }
    return ran.exit_code;
}

static int cmd_publish(VJPackageManager* pm, int argc, char** argv) {
    (void)argc;
    (void)argv;

    VJPackagePublishResult const published = pm_publish(pm);
    if (!published.value) {
        fprintf(stderr, "Error: %s\n",
                published.message ? published.message : pm_get_error(pm));
        return 1;
    }

    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 0;
    }
    
    const char* command = argv[1];
    
    // Handle help and version first
    if (strcmp(command, "help") == 0 || strcmp(command, "--help") == 0 ||
        strcmp(command, "-h") == 0) {
        print_usage();
        return 0;
    }
    
    if (strcmp(command, "--version") == 0 || strcmp(command, "-v") == 0) {
        print_version();
        return 0;
    }
    
    // Create arena and package manager
    Arena* arena = arena_create(size_t{64} * 1024);  // 64KB arena
    if (!arena) {
        fprintf(stderr, "Error: Failed to allocate memory\n");
        return 1;
    }
    
    // Parse global options
    VJPackageManagerConfig config = {
        .project_root = ".",
        .packages_dir = "vj_packages",
        .global_dir = nullptr,
        .registries = nullptr,
        .registry_count = 0,
        .save_exact = false,
        .production = false,
        .frozen_lockfile = false,
    };
    VJRegistryConfig registry_config = {};
    
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--production") == 0) {
            config.production = true;
        } else if (strcmp(argv[i], "--frozen") == 0) {
            config.frozen_lockfile = true;
        }
    }

    const char* registry_env_error = apply_registry_env(&config, &registry_config);
    if (registry_env_error) {
        fprintf(stderr, "Error: %s\n", registry_env_error);
        arena_destroy(arena);
        return 1;
    }
    
    VJPackageManagerCreateResult const created = pm_create(arena, &config);
    if (!created.value) {
        fprintf(stderr, "Error: %s\n",
                created.message ? created.message : "package manager creation failed");
        arena_destroy(arena);
        return 1;
    }
    VJPackageManager* pm = created.value;
    
    int result = 0;
    int const cmd_argc = argc - 2;
    char** cmd_argv = argv + 2;
    
    // Dispatch command
    if (strcmp(command, "init") == 0) {
        result = cmd_init(pm, cmd_argc, cmd_argv);
    } else if (strcmp(command, "install") == 0 || strcmp(command, "i") == 0) {
        result = cmd_install(pm, cmd_argc, cmd_argv);
    } else if (strcmp(command, "add") == 0) {
        result = cmd_add(pm, cmd_argc, cmd_argv);
    } else if (strcmp(command, "remove") == 0 || strcmp(command, "rm") == 0) {
        result = cmd_remove(pm, cmd_argc, cmd_argv);
    } else if (strcmp(command, "list") == 0 || strcmp(command, "ls") == 0) {
        result = cmd_list(pm, cmd_argc, cmd_argv);
    } else if (strcmp(command, "run") == 0) {
        result = cmd_run(pm, cmd_argc, cmd_argv);
    } else if (strcmp(command, "publish") == 0) {
        result = cmd_publish(pm, cmd_argc, cmd_argv);
    } else if (strcmp(command, "update") == 0) {
        const char* pkg = cmd_argc > 0 ? cmd_argv[0] : nullptr;
        VJPackageUpdateResult const updated = pm_update(pm, pkg);
        if (!updated.value) {
            fprintf(stderr, "Error: %s\n",
                    updated.message ? updated.message : pm_get_error(pm));
            result = 1;
        }
    } else if (strcmp(command, "outdated") == 0) {
        VJPackageOutdatedResult const outdated = pm_outdated(pm);
        if (!outdated.value) {
            fprintf(stderr, "Error: %s\n",
                    outdated.message ? outdated.message : pm_get_error(pm));
            result = 1;
        }
    } else if (strcmp(command, "audit") == 0) {
        VJPackageAuditResult const audited = pm_audit(pm);
        if (!audited.value) {
            fprintf(stderr, "Error: %s\n",
                    audited.message ? audited.message : pm_get_error(pm));
            result = 1;
        } else {
            printf("Found %d vulnerabilities\n", audited.vulnerability_count);
        }
    } else if (strcmp(command, "cache") == 0 && cmd_argc > 0 && 
               strcmp(cmd_argv[0], "clean") == 0) {
        VJPackageCacheCleanResult const cleaned = pm_cache_clean(pm);
        if (!cleaned.value) {
            fprintf(stderr, "Error: %s\n",
                    cleaned.message ? cleaned.message : pm_get_error(pm));
            result = 1;
        } else {
            printf("Cache cleaned\n");
        }
    } else {
        fprintf(stderr, "Unknown command: %s\n", command);
        fprintf(stderr, "Run 'vjpm help' for usage\n");
        result = 1;
    }
    
    // Cleanup
    pm_free(pm);
    arena_destroy(arena);
    
    return result;
}
