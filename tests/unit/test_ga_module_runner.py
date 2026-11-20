import fcntl
import importlib.util
import json
import os
from contextlib import nullcontext
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[2] / 'scripts/checks/product/vjblog/run_ga_module.py'
spec = importlib.util.spec_from_file_location('vjblog_ga_module_runner', SCRIPT)
runner = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = runner
spec.loader.exec_module(runner)


class GaModuleRunnerTest(unittest.TestCase):
    def test_runner_requires_exactly_one_selected_module(self):
        for arguments in ([], ['--all']):
            with self.subTest(arguments=arguments), \
                    patch.object(runner.sys, 'argv', [str(SCRIPT), *arguments]):
                with self.assertRaises(SystemExit) as error:
                    runner.main()
                self.assertEqual(error.exception.code, 2)

    def test_multi_lane_and_http_owners_reject_missing_selector_before_work(self):
        selector_owners = {}
        for module in runner.MODULES:
            variable = ('VJBLOG_GA_LANE' if module.test_lane is not None else
                        'VJBLOG_GA_CASE' if module.test_case is not None else None)
            if variable is None:
                continue
            for owner in module.owners:
                if owner.endswith('.sh') and f'{variable}:-}}' in (runner.ROOT / owner).read_text():
                    selector_owners[owner] = variable

        self.assertEqual(len(selector_owners), 5)
        for owner, variable in selector_owners.items():
            with self.subTest(owner=owner):
                environment = os.environ.copy()
                for key in tuple(environment):
                    if key.startswith(('VJ_', 'VJBLOG_')):
                        environment.pop(key)
                completed = subprocess.run(
                    ['bash', str(runner.ROOT / owner)], cwd=runner.ROOT,
                    env=environment, capture_output=True, text=True,
                )
                self.assertEqual(completed.returncode, 2, completed.stderr)
                self.assertIn(f'{variable} must select', completed.stderr)
                self.assertNotIn('PASS', completed.stdout)

    def test_catalog_has_independent_unique_modules(self):
        ids = [module.module_id for module in runner.MODULES]
        self.assertEqual(len(ids), 44)
        self.assertEqual(len(ids), len(set(ids)))
        self.assertEqual(len(ids), len(runner.MODULE_MAP))
        self.assertTrue(all(module.description and module.owners for module in runner.MODULES))
        service_ids = {module.module_id for module in runner.MODULES
                       if module.executor == 'service-correctness'}
        custom_ids = service_ids | {'service-correctness-equivalence'}
        client_ids = {module.module_id for module in runner.MODULES
                       if module.executor == 'react-client'}
        self.assertEqual(set(runner.MAKE_TARGETS) | client_ids | custom_ids, set(ids))
        for target in set(runner.MAKE_TARGETS.values()):
            selected_modules = [module for module in runner.MODULES if module.make_target == target]
            if len(selected_modules) > 1:
                lanes = [module.test_lane for module in selected_modules]
                cases = [module.test_case for module in selected_modules]
                selectors = lanes if all(value is not None for value in lanes) else cases
                self.assertTrue(all(selectors))
                self.assertEqual(len(set(selectors)), len(selected_modules))
        self.assertEqual(client_ids, {'react-client-api-contract', 'react-client-runtime-config',
                                     'react-client-build'})
        self.assertEqual(runner.MODULE_MAP['native-artifact-startup'].executor,
                         'native-artifact-startup')
        self.assertEqual(runner.MODULE_MAP['native-artifact-startup'].contract_version, '9')
        self.assertEqual(runner.EXECUTOR_CONTRACT_VERSIONS['native-artifact-startup'], '9')
        self.assertEqual(runner.EXECUTOR_CONTRACT_VERSIONS['route-boundary'], '2')
        self.assertTrue(all(runner.MODULE_MAP[module_id].contract_version == '9' for module_id in (
            *(f'api-http-{case}' for case in (
                'readiness', 'health-recovery', 'posts-collection', 'request-id-ascii-limit',
                'request-id-oversized', 'request-id-invalid', 'unknown-route',
                'search-query-required', 'method-rejected', 'cors-preflight',
            )), 'jwt-migration',
        )))
        self.assertEqual(runner.MODULE_MAP['jwt-security-http'].contract_version, '10')
        excluded_executors = client_ids | {'native-artifact-startup', 'service-correctness-equivalence',
                                           'route-boundary'}
        self.assertTrue(all(module.executor in {'make', 'service-correctness', 'route-boundary'}
                            for module in runner.MODULES
                            if module.module_id not in excluded_executors))
        self.assertTrue(all(module.source_roots is not None for module in runner.MODULES))
        self.assertEqual(
            {module.module_id for module in runner.MODULES if module.uses_runtime},
            set(runner.RUNTIME_MODULES),
        )
        source_modules = {
            'native-artifact-startup', 'schema-lifecycle-source', 'schema-lifecycle-program',
            'publish-worker-source', 'publish-worker-program', 'publish-worker-aot',
            'publish-worker-loop-source', 'publish-worker-loop-program', 'publish-worker-loop-aot',
            'host-effects-source', 'host-effects-program',
            'host-effects-aot', 'api-http-readiness', 'api-http-health-recovery',
            'api-http-posts-collection', 'api-http-request-id-ascii-limit',
            'api-http-request-id-oversized', 'api-http-request-id-invalid',
            'api-http-unknown-route', 'api-http-search-query-required',
            'api-http-method-rejected', 'api-http-cors-preflight', 'jwt-migration',
            'jwt-security-http', 'service-correctness-source-express',
            'service-correctness-source-blog', 'service-correctness-program-express',
            'service-correctness-program-blog', 'service-correctness-aot-express',
            'service-correctness-aot-blog',
        }
        self.assertTrue(all(runner.MODULE_MAP[module].source_entries for module in source_modules))
        self.assertTrue(all(not runner.MODULE_MAP[module].source_roots for module in source_modules))
        self.assertEqual(runner.MODULE_MAP['npm-package'].path_inventory_roots, ('vjblog',))
        helper = 'scripts/lib/artifacts/require_root.sh'
        for module in ('clean-machine-onboarding', 'api-http-readiness', 'jwt-migration', 'jwt-security-http'):
            self.assertIn(helper, runner.MODULE_MAP[module].owners)
        linux_container = runner.MODULE_MAP['linux-container']
        self.assertIn('vjblog/scripts/env-file.mjs', linux_container.owners)
        self.assertEqual(linux_container.contract_version, '8')
        self.assertEqual(runner.MODULE_MAP['release-artifacts'].tracked_path_roots, ('vjblog',))
        self.assertEqual(runner.MODULE_MAP['npm-package'].path_inventory_roots, ('vjblog',))
        self.assertFalse(runner.MODULE_MAP['npm-package'].source_roots)
        self.assertEqual(
            runner.MODULE_MAP['clean-machine-onboarding'].source_entries,
            ('vjblog/api.vj', 'vjblog/migrate.vj'),
        )
        self.assertEqual(
            {module.module_id: module.port_environment for module in runner.MODULES
             if module.port_environment},
            {
                'native-artifact-startup': ('VJBLOG_NATIVE_ARTIFACT_PORT',),
                'jwt-migration': ('VJBLOG_JWT_MIGRATION_PORT',),
                'jwt-security-http': ('VJBLOG_JWT_HTTP_PORT',),
                'route-boundary-reason': ('VJBLOG_BOUNDARY_CHECK_PORT',),
                **{f'service-correctness-{lane}-express': ('BENCHMARK_PORT',)
                   for lane in ('source', 'program', 'aot')},
                **{f'service-correctness-{lane}-blog': ('VJBLOG_PORT',)
                   for lane in ('source', 'program', 'aot')},
            } | {f'api-http-{case}': ('VJBLOG_HTTP_PORT',) for case in (
                'readiness', 'health-recovery', 'posts-collection', 'request-id-ascii-limit',
                'request-id-oversized', 'request-id-invalid', 'unknown-route',
                'search-query-required', 'method-rejected', 'cors-preflight',
            )},
        )
        self.assertEqual(
            {module.module_id: (module.evidence_environment, module.evidence_filename)
             for module in runner.MODULES if module.evidence_environment},
            {
                'checked-package-invalidation': ('VJ_INVALIDATION_EVIDENCE_DIR', 'acceptance'),
                'package-cycle-rejection': ('VJ_CYCLE_EVIDENCE_DIR', 'acceptance'),
                'native-artifact-startup': ('VJBLOG_NATIVE_ARTIFACT_TIMING_FILE', 'startup-timing.json'),
                'host-effects-source': ('VJBLOG_HOST_EFFECTS_EVIDENCE_DIR', 'acceptance'),
                'host-effects-program': ('VJBLOG_HOST_EFFECTS_EVIDENCE_DIR', 'acceptance'),
                'host-effects-aot': ('VJBLOG_HOST_EFFECTS_EVIDENCE_DIR', 'acceptance'),
            },
        )
        for module_id in ('schema-lifecycle-source', 'schema-lifecycle-program',
                          'publish-worker-source', 'publish-worker-program', 'publish-worker-aot',
                          'publish-worker-loop-source', 'publish-worker-loop-program',
                          'publish-worker-loop-aot',
                          'host-effects-source', 'host-effects-program', 'host-effects-aot'):
            self.assertEqual(runner.MODULE_MAP[module_id].test_lane, module_id.rsplit('-', 1)[-1])
        for module in runner.MODULES:
            if module.module_id.startswith('api-http-'):
                case_id = module.module_id.removeprefix('api-http-')
                self.assertEqual(module.test_case, case_id)
                self.assertIn(f'vjblog/tests/integration/publicApiHttpCases/{case_id}.sh', module.owners)
                self.assertIn('vjblog/tests/integration/test_public_api_http.sh', module.owners)
        service_modules = {module.module_id: module.executor_args for module in runner.MODULES
                           if module.executor == 'service-correctness'}
        self.assertEqual(service_modules, {
            f'service-correctness-{lane}-{workload}': (lane, workload)
            for lane in ('source', 'program', 'aot') for workload in ('express', 'blog')
        })
        self.assertEqual(runner.MODULE_MAP['service-correctness-equivalence'].executor,
                         'service-correctness-equivalence')
        self.assertEqual(
            runner.MODULE_MAP['service-correctness-equivalence'].depends_on,
            tuple(f'service-correctness-{lane}-{workload}'
                  for lane in ('source', 'program', 'aot') for workload in ('express', 'blog')),
        )
        self.assertTrue({
            'api-dependency-boundary', 'operations-recovery', 'route-boundary-reason',
        } <= set(ids))
        self.assertEqual(runner.MODULE_MAP['route-boundary-reason'].executor, 'route-boundary')

    def test_every_catalog_selector_is_consumed_by_a_fingerprinted_owner(self):
        for module in runner.MODULES:
            with self.subTest(module=module.module_id):
                runner.validate_module_selector_owner(module)

    def test_module_split_without_an_owned_selector_consumer_is_not_accepted(self):
        module = runner.ModuleSpec(
            'test-lane', 'test lane', ('unrelated-owner.sh',), (), 'check-test-lane', True,
            test_lane='source',
        )
        with tempfile.TemporaryDirectory() as tmp, patch.object(runner, 'ROOT', Path(tmp)):
            owner = Path(tmp) / 'unrelated-owner.sh'
            owner.write_text('echo running every lane: VJBLOG_GA_LANE source\n', encoding='utf-8')
            with self.assertRaisesRegex(RuntimeError, 'without a consuming dispatch owner'):
                runner.validate_module_selector_owner(module)

    def test_make_module_execution_comes_from_its_catalog_target(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(runner, 'free_port', return_value=41001):
            work_root = Path(tmp) / 'work'
            work_root.mkdir()
            producer = Path(tmp) / 'producer'
            for module in runner.MODULES:
                if module.executor != 'make':
                    continue
                with self.subTest(module=module.module_id):
                    command, _ = runner.command_for(module.module_id, work_root, producer)
                    if module.executor == 'make':
                        self.assertEqual(command, ['make', module.make_target])

    def test_every_module_uses_declared_private_paths_and_ports(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(runner, 'free_port', return_value=41001), \
                patch.object(runner, 'prepare_client_copy', side_effect=lambda work: work / 'vjblog'), \
                patch.object(runner, 'current_service_module_receipt',
                             side_effect=lambda module_id, producer: producer / 'receipts' / (module_id + '.json')):
            root = Path(tmp)
            producer = root / 'producer'
            for module in runner.MODULES:
                with self.subTest(module=module.module_id):
                    work = root / module.module_id / 'work'
                    evidence = root / module.module_id / 'evidence'
                    work.mkdir(parents=True)
                    evidence.mkdir(parents=True)
                    command, env = runner.command_for(module.module_id, work, producer, evidence)
                    self.assertEqual(Path(env['HOME']), work / 'home')
                    self.assertEqual(Path(env['TMPDIR']), work / 'tmp')
                    self.assertEqual(Path(env['VJ_ENV_FILE']), evidence / 'module.env')
                    self.assertEqual(Path(env['VJ_ENV_FILE']).read_text(), '')
                    for variable in module.port_environment:
                        self.assertEqual(env[variable], '41001')
                    for other in runner.MODULES:
                        if other.module_id != module.module_id:
                            self.assertNotEqual(env['HOME'], root / other.module_id / 'work' / 'home')
                    if module.evidence_environment:
                        evidence_path = evidence / module.evidence_filename
                        self.assertEqual(Path(env[module.evidence_environment]), evidence_path)
                        if not evidence_path.suffix:
                            self.assertTrue(evidence_path.is_dir())
                    if module.executor == 'service-correctness':
                        lane, workload = module.executor_args
                        self.assertEqual(command[-4:], ['--lanes', lane, '--workloads', workload])
                        self.assertEqual(Path(command[command.index('--evidence') + 1]),
                                         evidence / 'service-correctness')
                    if module.executor == 'service-correctness-equivalence':
                        self.assertTrue(command[1].endswith('compare_vj_service_correctness_modules.py'))
                        self.assertEqual(command.count('--evidence'), 1)
                        self.assertEqual(sum(argument.startswith('--source-') or argument.startswith('--program-') or
                                             argument.startswith('--aot-') for argument in command), 6)

    def test_module_environment_ignores_checkout_env_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            work = root / 'work'
            evidence = root / 'evidence'
            work.mkdir()
            evidence.mkdir()
            producer = root / 'producer'
            with patch.dict(runner.os.environ, {
                    'VJ_ENV_FILE': '/checkout/vjblog/.env',
                    'VJBLOG_PORT': '3317',
                    'VJ_ARTIFACT_ROOT': '/checkout/zig-out',
            }, clear=False):
                env = runner.isolated_environment('api-http-readiness', work, producer, evidence)
            self.assertEqual(Path(env['VJ_ENV_FILE']), evidence / 'module.env')
            self.assertEqual(Path(env['VJ_ENV_FILE']).read_text(), '')
            self.assertNotEqual(env.get('VJBLOG_PORT'), '3317')
            self.assertEqual(env['VJ_ARTIFACT_ROOT'], str(producer))

    def test_concurrent_modules_reserve_distinct_ports_until_their_runs_finish(self):
        with tempfile.TemporaryDirectory() as tmp:
            git_common = Path(tmp) / '.git'
            with patch.object(runner, 'git_common_dir', return_value=git_common), \
                    patch.object(runner, 'free_port', side_effect=(41001, 41001, 41002)):
                with runner.module_port_leases('api-http-readiness') as first:
                    with runner.module_port_leases('jwt-security-http') as second:
                        self.assertEqual(first, {'VJBLOG_HTTP_PORT': 41001})
                        self.assertEqual(second, {'VJBLOG_JWT_HTTP_PORT': 41002})

    def test_command_uses_the_port_lease_assigned_to_its_module(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            work = root / 'work'
            work.mkdir()
            evidence = root / 'evidence'
            evidence.mkdir()
            with patch.object(runner, 'free_port', side_effect=AssertionError('port lease was bypassed')):
                _, env = runner.command_for('api-http-readiness', work, root / 'producer', evidence,
                                            {'VJBLOG_HTTP_PORT': 42017})
            self.assertEqual(env['VJBLOG_HTTP_PORT'], '42017')

    def test_route_boundary_builds_private_artifacts_and_uses_leased_port(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            work = root / 'work'
            evidence = root / 'evidence'
            work.mkdir()
            evidence.mkdir()
            command, env = runner.command_for(
                'route-boundary-reason', work, root / 'producer', evidence,
                {'VJBLOG_BOUNDARY_CHECK_PORT': 42018},
            )
            self.assertEqual(env['VJBLOG_BOUNDARY_CHECK_PORT'], '42018')
            self.assertEqual(Path(env['VJBLOG_API_BINARY']), work / 'artifacts/api')
            self.assertEqual(Path(env['VJBLOG_MIGRATE_BINARY']), work / 'artifacts/migrate')
            self.assertEqual(Path(env['VJBLOG_PACKAGE_ROOT']), work / 'vjblog')
            self.assertEqual(Path(env['VJ_WORKSPACE_ROOT']), runner.ROOT)
            self.assertEqual(Path(command[-1]), work / 'vjblog')
            self.assertIn('npm --prefix "$1" run build:api', command[2])
            self.assertIn('make check-vjblog-route-boundary-reason', command[2])

    def test_owned_shell_checks_fail_fast(self):
        for module in runner.MODULES:
            for owner in module.owners:
                path = runner.ROOT / owner
                if path.suffix != '.sh' or not path.is_file():
                    continue
                if '/publicApiHttpCases/' in owner:
                    continue
                with self.subTest(module=module.module_id, owner=owner):
                    commands = [
                        line.strip() for line in path.read_text().splitlines()[:10]
                        if line.strip() and not line.lstrip().startswith('#')
                    ]
                    self.assertIn('set -euo pipefail', commands)

    def test_owned_javascript_entrypoints_include_their_local_import_closure(self):
        dependencies = runner.local_javascript_dependencies(
            runner.ROOT,
            runner.ROOT / 'vjblog/scripts/build-api.mjs',
        )
        relative = {path.relative_to(runner.ROOT).as_posix() for path in dependencies}
        self.assertEqual(relative, {
            'vjblog/scripts/artifact-manifest.mjs',
            'vjblog/scripts/env-file.mjs',
        })

    def test_owned_python_entrypoints_include_transitive_local_imports(self):
        dependencies = runner.local_python_dependencies(
            runner.ROOT,
            runner.ROOT / 'scripts/checks/product/correctness_evidence.py',
        )
        relative = {path.relative_to(runner.ROOT).as_posix() for path in dependencies}
        self.assertTrue({
            'scripts/checks/product/check_vj_service_correctness.py',
            'scripts/build/release/cpp_release_inputs.py',
            'scripts/build/release/cpp_release_content.py',
            'scripts/build/release/cpp_release_schema.py',
            'scripts/build/release/stage_cpp_runtime.py',
        } <= relative)

    def test_source_fingerprints_follow_only_each_entry_import_closure(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'vjblog/src/api').mkdir(parents=True)
            (root / 'vjblog/src/worker').mkdir(parents=True)
            (root / 'vjblog/api.vj').write_text('import routes from "vjblog/src/api/routes";\n')
            api_route = root / 'vjblog/src/api/routes.vj'
            api_route.write_text('import stdio from "std.io";\n')
            (root / 'vjblog/worker.vj').write_text('import service from "vjblog/src/worker/service";\n')
            (root / 'vjblog/src/worker/service.vj').write_text('func run() -> int { return 0; }\n')
            unrelated = root / 'vjblog/src/unrelated.vj'
            unrelated.write_text('func unused() -> int { return 1; }\n')
            modules = {
                'api': runner.ModuleSpec('api', 'api', (), (), 'api-target', True,
                                         source_entries=('vjblog/api.vj',)),
                'worker': runner.ModuleSpec('worker', 'worker', (), (), 'worker-target', True,
                                            source_entries=('vjblog/worker.vj',)),
            }

            def fingerprints():
                runner.sha256.cache_clear()
                runner.source_dependency_files.cache_clear()
                with patch.object(runner, 'ROOT', root):
                    with patch.object(runner, 'MODULE_MAP', modules):
                        with patch.object(runner, 'make_target_fingerprint', side_effect=lambda key: key.encode()):
                            return runner.module_fingerprint('api'), runner.module_fingerprint('worker')

            initial_api, initial_worker = fingerprints()
            unrelated.write_text('func unused() -> int { return 2; }\n')
            self.assertEqual(fingerprints(), (initial_api, initial_worker))
            api_route.write_text('import stdio from "std.io";\nfunc changed() -> int { return 2; }\n')
            changed_api, unchanged_worker = fingerprints()
            self.assertNotEqual(changed_api, initial_api)
            self.assertEqual(unchanged_worker, initial_worker)

    def test_module_fingerprint_tracks_local_javascript_helpers(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            entry = root / 'checks/build.mjs'
            helper = root / 'checks/helper.mjs'
            entry.parent.mkdir()
            entry.write_text('import { value } from "./helper.mjs";\n')
            helper.write_text('export const value = 1;\n')
            spec = runner.ModuleSpec('build', 'build', ('checks/build.mjs',), (), 'build-target', False)

            def fingerprint():
                runner.sha256.cache_clear()
                runner.local_javascript_dependencies.cache_clear()
                with patch.object(runner, 'ROOT', root):
                    with patch.object(runner, 'MODULE_MAP', {'build': spec}):
                        with patch.object(runner, 'make_target_fingerprint', return_value=b'target'):
                            return runner.module_fingerprint('build')

            initial = fingerprint()
            helper.write_text('export const value = 2;\n')
            self.assertNotEqual(fingerprint(), initial)

    def test_module_fingerprint_tracks_transitive_python_helpers(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            entry = root / 'scripts/checks/product/check.py'
            helper = root / 'scripts/checks/product/helper.py'
            release_helper = root / 'scripts/build/release/release_helper.py'
            entry.parent.mkdir(parents=True)
            release_helper.parent.mkdir(parents=True)
            entry.write_text('from helper import value\n')
            helper.write_text('from release_helper import version\nvalue = version\n')
            release_helper.write_text('version = 1\n')
            module = runner.ModuleSpec('python-check', 'python check',
                                       ('scripts/checks/product/check.py',), (), 'python-check', False)

            def fingerprint():
                runner.sha256.cache_clear()
                runner.local_python_dependencies.cache_clear()
                with patch.object(runner, 'ROOT', root), \
                        patch.object(runner, 'MODULE_MAP', {'python-check': module}), \
                        patch.object(runner, 'make_target_fingerprint', return_value=b'target'):
                    return runner.module_fingerprint('python-check')

            initial = fingerprint()
            release_helper.write_text('version = 2\n')
            self.assertNotEqual(fingerprint(), initial)

    def test_package_inventory_fingerprint_tracks_packaged_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            package = root / 'vjblog'
            package.mkdir()
            (package / 'package.json').write_text('{"files": ["api.vj"]}\n')
            checker = root / 'scripts/check-package.py'
            checker.parent.mkdir()
            checker.write_text('print("check")\n')
            spec = runner.ModuleSpec('npm-package', 'package', ('scripts/check-package.py',),
                                     ('vjblog',), 'npm-target', False)

            def fingerprint():
                runner.sha256.cache_clear()
                runner.tree_fingerprint.cache_clear()
                with patch.object(runner, 'ROOT', root):
                    with patch.object(runner, 'MODULE_MAP', {'npm-package': spec}):
                        with patch.object(runner, 'make_target_fingerprint', return_value=b'target'):
                            return runner.module_fingerprint('npm-package')

            initial = fingerprint()
            (package / 'package.json').write_text('{"files": ["api.vj", "README.md"]}\n')
            self.assertNotEqual(fingerprint(), initial)

    def test_path_inventory_tracks_paths_without_coupling_unrelated_file_contents(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            package = root / 'vjblog'
            package.mkdir()
            check = package / 'tests/integration/check.sh'
            check.parent.mkdir(parents=True)
            check.write_text('first implementation\n')
            spec = runner.ModuleSpec(
                'package', 'package', (), (), 'package-target', False,
                path_inventory_roots=('vjblog',),
            )

            def fingerprint():
                with patch.object(runner, 'ROOT', root), \
                        patch.object(runner, 'MODULE_MAP', {'package': spec}), \
                        patch.object(runner, 'make_target_fingerprint', return_value=b'target'):
                    return runner.module_fingerprint('package')

            initial = fingerprint()
            check.write_text('changed implementation, same package path\n')
            self.assertEqual(fingerprint(), initial)
            (package / 'new-package-file.txt').write_text('new path\n')
            self.assertNotEqual(fingerprint(), initial)

    def test_legacy_pass_requires_the_former_broad_source_inputs_to_match(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            (root / 'vjblog/src').mkdir(parents=True)
            (root / 'scripts').mkdir()
            (root / 'vjblog/api.vj').write_text('import route from "vjblog/src/route";\n')
            (root / 'vjblog/src/route.vj').write_text('func route() -> int { return 1; }\n')
            unrelated = root / 'vjblog/src/unrelated.vj'
            unrelated.write_text('func unused() -> int { return 0; }\n')
            (root / 'scripts/check.sh').write_text('exit 0\n')
            evidence = root / 'evidence'
            spec = runner.ModuleSpec(
                'api-http-readiness', 'api', ('scripts/check.sh',), (), 'api-target', True,
                source_entries=('vjblog/api.vj',),
            )
            with patch.object(runner, 'ROOT', root):
                with patch.object(runner, 'EVIDENCE', evidence):
                    with patch.object(runner, 'MODULE_MAP', {'api-http-readiness': spec}):
                        with patch.object(runner, 'make_target_fingerprint', return_value=b'target'):
                            runner.sha256.cache_clear()
                            runner.tree_fingerprint.cache_clear()
                            runner.source_dependency_files.cache_clear()
                            legacy_fingerprint = runner.legacy_server_module_fingerprint('api-http-readiness')
                            path = runner.receipt_path('api-http-readiness', 'target', 'producer', legacy_fingerprint)
                            runner.write_json_atomic(path, {
                                'schema': 'vjblog-ga-module-result/v1',
                                'runnerContractVersion': runner.RUNNER_CONTRACT_VERSION,
                                'module': 'api-http-readiness',
                                'status': 'passed',
                                'exitCode': 0,
                                'targetIdentity': 'target',
                                'producerSha256': 'producer',
                                'moduleSourceFingerprint': legacy_fingerprint,
                            })
                            self.assertTrue(runner.receipt_is_current('api-http-readiness', 'target', 'producer'))
                            unrelated.write_text('func unused() -> int { return 2; }\n')
                            runner.sha256.cache_clear()
                            runner.tree_fingerprint.cache_clear()
                            self.assertFalse(runner.receipt_is_current('api-http-readiness', 'target', 'producer'))

    def test_runtime_identity_is_limited_to_modules_that_execute_vj(self):
        self.assertTrue({
            'checked-package-invalidation', 'package-cycle-rejection',
            'clean-machine-onboarding', 'api-http-readiness',
        } <= runner.RUNTIME_MODULES)
        self.assertNotIn('linux-container', runner.RUNTIME_MODULES)
        self.assertEqual(runner.module_identity('linux-container', None), ('source-tree', None))
        self.assertEqual(runner.module_identity('release-artifacts', None), ('source-tree', None))
        self.assertEqual(runner.module_identity('api-http-readiness', None), ('runtime-unavailable', None))

    def test_runtime_modules_pin_all_vj_binary_selectors_to_the_selected_producer(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(runner.os.environ, {
            'VJ_ARTIFACT_ROOT': '/ambient/producer',
            'VJ_BIN': '/ambient/vj',
            'VJ_CANDIDATE_BIN': '/ambient/candidate-vj',
        }):
            root = Path(tmp) / 'producer'
            binary = root / 'bin/vj'
            binary.parent.mkdir(parents=True)
            binary.write_bytes(b'vj')
            env = runner.isolated_environment('native-artifact-startup', Path(tmp) / 'work', root,
                                              Path(tmp) / 'evidence')
            self.assertEqual(env['VJ_ARTIFACT_ROOT'], str(root))
            self.assertEqual(env['VJ_BIN'], str(binary))
            self.assertEqual(env['VJ_CANDIDATE_BIN'], str(binary))
            self.assertEqual(env['VJ_STDLIB_PATH'], str(root / 'cpp-runtime/stdlib/std'))

    def test_every_module_owns_its_temporary_environment_and_runtime_selection(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(runner.os.environ, {
            'VJ_ARTIFACT_ROOT': '/ambient/producer',
            'VJ_BIN': '/ambient/vj',
            'VJ_CANDIDATE_BIN': '/ambient/candidate-vj',
            'VJBLOG_ROOT': '/shared/database',
            'npm_config_cache': '/shared/npm-cache',
            'XDG_CACHE_HOME': '/shared/xdg-cache',
        }):
            base = Path(tmp)
            producer = base / 'producer'
            for module in runner.MODULES:
                with self.subTest(module=module.module_id):
                    work = base / module.module_id
                    evidence = work / 'evidence'
                    env = runner.isolated_environment(module.module_id, work, producer, evidence)
                    for key in ('HOME', 'TMPDIR', 'PYTHONPYCACHEPREFIX', 'VJ_RUN_CACHE_DIR', 'npm_config_cache',
                                'npm_config_userconfig', 'npm_config_globalconfig',
                                'XDG_CACHE_HOME', 'XDG_CONFIG_HOME', 'XDG_DATA_HOME',
                                'XDG_STATE_HOME'):
                        with self.subTest(module=module.module_id, key=key):
                            self.assertTrue(Path(env[key]).is_relative_to(work),
                                            f'{key} escaped module scratch root')
                    if module.module_id == 'checked-package-invalidation':
                        self.assertNotIn('VJ_RUN_USE_ADJACENT_ARTIFACT', env)
                    else:
                        self.assertEqual(env['VJ_RUN_USE_ADJACENT_ARTIFACT'], '0')
                    if module.uses_runtime:
                        self.assertEqual(env['VJ_ARTIFACT_ROOT'], str(producer))
                        self.assertEqual(env['VJ_BIN'], str(producer / 'bin/vj'))
                        self.assertEqual(env['VJ_CANDIDATE_BIN'], str(producer / 'bin/vj'))
                        self.assertEqual(env['VJ_STDLIB_PATH'], str(producer / 'cpp-runtime/stdlib/std'))
                    else:
                        for key in ('VJ_ARTIFACT_ROOT', 'VJ_BIN', 'VJ_CANDIDATE_BIN',
                                    'VJ_STDLIB_PATH', 'VJBLOG_ROOT'):
                            self.assertNotIn(key, env)

    def test_runtime_modules_get_distinct_scratch_and_service_ports(self):
        with tempfile.TemporaryDirectory() as tmp:
            first = Path(tmp) / 'first'
            second = Path(tmp) / 'second'
            first.mkdir()
            second.mkdir()
            with patch.object(runner, 'free_port', side_effect=[41001, 41002]):
                api_command, api_env = runner.command_for('api-http-readiness', first, Path(tmp) / 'producer-a')
                jwt_command, jwt_env = runner.command_for('jwt-security-http', second, Path(tmp) / 'producer-b')
            self.assertEqual(api_command, ['make', 'check-vjblog-api-http'])
            self.assertEqual(jwt_command, ['make', 'check-vjblog-jwt-http'])
            self.assertNotEqual(api_env['TMPDIR'], jwt_env['TMPDIR'])
            self.assertEqual(api_env['VJBLOG_HTTP_PORT'], '41001')
            self.assertEqual(jwt_env['VJBLOG_JWT_HTTP_PORT'], '41002')

    def test_single_module_reuses_selected_producer_without_building(self):
        root = Path('/tmp/vjblog-ga-existing-producer')
        calls = []
        def resolve_artifact(*, build):
            calls.append(build)
            return root

        def run_modules(*args, **kwargs):
            self.assertEqual(calls, [False])
            calls.append('module')
            return (1, 0, [], [])

        with patch.object(runner.sys, 'argv', [str(SCRIPT), '--module', 'service-correctness-equivalence']), \
                patch.object(runner, 'artifact_root', side_effect=resolve_artifact), \
                patch.object(runner, 'run_selected_module', side_effect=run_modules):
            self.assertEqual(runner.main(), 0)
        self.assertEqual(calls, [False, 'module'])

    def test_module_status_lists_each_current_receipt_once(self):
        with tempfile.TemporaryDirectory() as tmp:
            evidence = Path(tmp)
            with patch.object(runner, 'EVIDENCE', evidence):
                module_id = 'release-artifacts'
                fingerprint = runner.module_fingerprint(module_id)
                receipt = runner.receipt_path(module_id, 'source-tree', None, fingerprint)
                self.assertEqual(runner.accepted_modules(None), ())
                receipt.parent.mkdir(parents=True)
                receipt.write_text(json.dumps({
                    'schema': 'vjblog-ga-module-result/v1',
                    'runnerContractVersion': runner.RUNNER_CONTRACT_VERSION,
                    'module': module_id,
                    'status': 'passed',
                    'exitCode': 0,
                    'targetIdentity': 'source-tree',
                    'producerSha256': None,
                    'moduleSourceFingerprint': fingerprint,
                }))
                self.assertEqual(runner.accepted_modules(None), (module_id,))
                receipt.write_text(json.dumps(json.loads(receipt.read_text())))
                self.assertEqual(runner.accepted_modules(None), (module_id,))

    def test_failed_forced_module_preserves_its_prior_receipt(self):
        with tempfile.TemporaryDirectory() as tmp:
            evidence = Path(tmp) / 'evidence'
            calls = []

            def record(module_id, root):
                calls.append(module_id)
                if module_id == 'release-artifacts':
                    return False, evidence
                identity, producer = runner.module_identity(module_id, root)
                fingerprint = runner.module_fingerprint(module_id)
                runner.write_json_atomic(runner.receipt_path(module_id, identity, producer, fingerprint), {
                    'schema': 'vjblog-ga-module-result/v1',
                    'runnerContractVersion': runner.RUNNER_CONTRACT_VERSION,
                    'module': module_id,
                    'status': 'passed',
                    'exitCode': 0,
                    'targetIdentity': identity,
                    'producerSha256': producer,
                    'moduleSourceFingerprint': fingerprint,
                })
                return True, evidence

            with patch.object(runner, 'EVIDENCE', evidence), \
                    patch.object(runner, 'module_lock', side_effect=lambda _: nullcontext()), \
                    patch.object(runner, 'run_module', side_effect=record):
                failed_identity, failed_producer = runner.module_identity('release-artifacts', None)
                failed_fingerprint = runner.module_fingerprint('release-artifacts')
                previous = runner.receipt_path('release-artifacts', failed_identity,
                                               failed_producer, failed_fingerprint)
                runner.write_json_atomic(previous, {
                    'schema': 'vjblog-ga-module-result/v1',
                    'runnerContractVersion': runner.RUNNER_CONTRACT_VERSION,
                    'module': 'release-artifacts',
                    'status': 'passed',
                    'exitCode': 0,
                    'targetIdentity': failed_identity,
                    'producerSha256': failed_producer,
                    'moduleSourceFingerprint': failed_fingerprint,
                })
                executed, already_accepted, failed, blocked = runner.run_selected_module(
                    'release-artifacts', None, force=True
                )

                self.assertEqual((executed, already_accepted, failed, blocked),
                                 (0, 0, ['release-artifacts'], []))
                self.assertEqual(calls, ['release-artifacts'])
                self.assertTrue(previous.exists())
                self.assertEqual(runner.accepted_modules(None), ('release-artifacts',))

    def test_dependent_module_is_blocked_without_running_its_missing_prerequisites(self):
        with patch.object(runner, 'module_lock', side_effect=lambda _: nullcontext()), \
                patch.object(runner, 'receipt_is_current', return_value=False), \
                patch.object(runner, 'run_module') as run_module:
            executed, already_accepted, failed, blocked = runner.run_selected_module(
                'service-correctness-equivalence', None, force=False
            )
        self.assertEqual((executed, already_accepted, failed), (0, 0, []))
        self.assertEqual(blocked, ['service-correctness-equivalence'])
        run_module.assert_not_called()

    def test_dependent_receipt_is_not_reused_before_dependency_checks(self):
        def current(module_id, *_):
            return module_id == 'service-correctness-equivalence'

        with patch.object(runner, 'module_lock', side_effect=lambda _: nullcontext()), \
                patch.object(runner, 'receipt_is_current', side_effect=current), \
                patch.object(runner, 'run_module') as run_module:
            executed, already_accepted, failed, blocked = runner.run_selected_module(
                'service-correctness-equivalence', None, force=False
            )

        self.assertEqual((executed, already_accepted, failed), (0, 0, []))
        self.assertEqual(blocked, ['service-correctness-equivalence'])
        run_module.assert_not_called()

    def test_dependent_fingerprint_and_receipt_follow_prerequisite_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            evidence = Path(tmp) / 'evidence'
            identity, producer = 'test-target', 'test-producer'
            module_ids = tuple(
                f'service-correctness-{lane}-{workload}'
                for lane in ('source', 'program', 'aot')
                for workload in ('express', 'blog')
            )

            def write_receipt(module_id):
                fingerprint = runner.module_fingerprint(module_id)
                runner.write_json_atomic(
                    runner.receipt_path(module_id, identity, producer, fingerprint),
                    {
                        'schema': 'vjblog-ga-module-result/v1',
                        'runnerContractVersion': runner.RUNNER_CONTRACT_VERSION,
                        'module': module_id,
                        'status': 'passed',
                        'exitCode': 0,
                        'targetIdentity': identity,
                        'producerSha256': producer,
                        'moduleSourceFingerprint': fingerprint,
                    },
                )

            with patch.object(runner, 'EVIDENCE', evidence):
                for module_id in module_ids:
                    write_receipt(module_id)
                write_receipt('service-correctness-equivalence')
                self.assertTrue(runner.receipt_is_current(
                    'service-correctness-equivalence', identity, producer
                ))

                missing_dependency = runner.receipt_path(
                    module_ids[0], identity, producer, runner.module_fingerprint(module_ids[0])
                )
                missing_dependency.unlink()

                self.assertFalse(runner.receipt_is_current(
                    'service-correctness-equivalence', identity, producer
                ))

    def test_module_fingerprint_changes_when_a_dependency_owner_changes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            base_owner = root / 'base.py'
            dependent_owner = root / 'dependent.py'
            base_owner.write_text('base = 1\n', encoding='utf-8')
            dependent_owner.write_text('dependent = 1\n', encoding='utf-8')
            modules = {
                'base': runner.ModuleSpec('base', 'base', ('base.py',), (), 'base-target', False),
                'dependent': runner.ModuleSpec(
                    'dependent', 'dependent', ('dependent.py',), (), 'dependent-target', False,
                    depends_on=('base',),
                ),
            }
            with patch.object(runner, 'ROOT', root), \
                    patch.object(runner, 'MODULE_MAP', modules), \
                    patch.object(runner, 'make_target_fingerprint', side_effect=lambda module: module.encode()):
                first = runner.module_fingerprint('dependent')
                base_owner.write_text('base = 2\n', encoding='utf-8')
                runner.sha256.cache_clear()
                second = runner.module_fingerprint('dependent')

        self.assertNotEqual(first, second)

    def test_executor_contract_change_invalidates_only_its_executor_modules(self):
        modules = {
            'make-owner': runner.ModuleSpec('make-owner', 'make owner', (), (), 'make-owner', False),
            'client-owner': runner.ModuleSpec(
                'client-owner', 'client owner', (), (), None, False, executor='react-client'),
        }
        versions = {'make': '8', 'react-client': '8'}

        def fingerprint(module_id):
            with patch.object(runner, 'MODULE_MAP', modules), \
                    patch.object(runner, 'EXECUTOR_CONTRACT_VERSIONS', versions), \
                    patch.object(runner, 'make_target_fingerprint', side_effect=lambda key: key.encode()):
                return runner.module_fingerprint(module_id)

        before_make = fingerprint('make-owner')
        before_client = fingerprint('client-owner')
        versions['react-client'] = '9'
        self.assertEqual(fingerprint('make-owner'), before_make)
        self.assertNotEqual(fingerprint('client-owner'), before_client)

    def test_receipt_from_old_isolation_contract_is_not_reused(self):
        with tempfile.TemporaryDirectory() as tmp:
            evidence = Path(tmp)
            with patch.object(runner, 'EVIDENCE', evidence):
                module_id = 'linux-container'
                fingerprint = runner.module_fingerprint(module_id)
                old = runner.receipt_path(module_id, 'source-tree', None, fingerprint)
                old.parent.mkdir(parents=True)
                old.write_text(json.dumps({
                    'schema': 'vjblog-ga-module-result/v1',
                    'runnerContractVersion': '4',
                    'module': module_id,
                    'status': 'passed',
                    'exitCode': 0,
                    'targetIdentity': 'source-tree',
                    'producerSha256': None,
                    'moduleSourceFingerprint': fingerprint,
                }))
                self.assertFalse(runner.receipt_is_current(module_id, 'source-tree', None))
                self.assertEqual(runner.accepted_modules(None), ())
                self.assertFalse(runner.receipt_is_current('api-http-readiness', 'aarch64-macos.new', 'new-producer'))

    def test_source_only_command_does_not_inherit_vj_artifact_root(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(runner.os.environ, {
            'VJ_ARTIFACT_ROOT': '/must/not/leak',
            'VJ_BIN': '/wrong/vj',
            'VJ_CANDIDATE_BIN': '/wrong/candidate',
            'VJBLOG_ROOT': '/shared/database',
            'VJBLOG_API_BINARY': '/shared/api',
            'VJ_INVALIDATION_EVIDENCE_DIR': '/shared/evidence',
            'npm_config_cache': '/shared/npm-cache',
            'XDG_CACHE_HOME': '/shared/xdg-cache',
        }):
            command, env = runner.command_for('linux-container', Path(tmp))
            self.assertEqual(command, ['make', 'check-vjblog-linux-container'])
            self.assertNotIn('VJ_ARTIFACT_ROOT', env)
            for key in ('VJ_BIN', 'VJ_CANDIDATE_BIN', 'VJBLOG_ROOT', 'VJBLOG_API_BINARY'):
                self.assertNotIn(key, env)
            self.assertNotEqual(env['npm_config_cache'], '/shared/npm-cache')
            self.assertNotEqual(env['XDG_CACHE_HOME'], '/shared/xdg-cache')
            self.assertTrue(Path(env['HOME']).is_relative_to(Path(tmp)))

    def test_react_client_drops_ambient_vite_build_overrides(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(runner.os.environ, {
            'VITE_API_BASE_URL': 'https://ambient.example.test',
        }):
            _, env = runner.command_for('react-client-build', Path(tmp))
            self.assertNotIn('VITE_API_BASE_URL', env)

    def test_module_drops_inherited_process_control_and_python_overrides(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(runner.os.environ, {
            'MAKEFLAGS': '-j32 VJ_ARTIFACT_ROOT=/shared/producer',
            'GNUMAKEFLAGS': '--shuffle',
            'MAKEOVERRIDES': 'VJBLOG_ROOT=/shared/database',
            'BASH_ENV': '/shared/bashrc',
            'NODE_OPTIONS': '--require /shared/bootstrap.js',
            'NODE_PATH': '/shared/node_modules',
            'PYTHONPATH': '/shared/python',
            'HTTPS_PROXY': 'http://proxy.invalid:8080',
        }):
            _, env = runner.command_for('linux-container', Path(tmp))
            for key in ('MAKEFLAGS', 'GNUMAKEFLAGS', 'MAKEOVERRIDES', 'BASH_ENV',
                        'NODE_OPTIONS', 'NODE_PATH', 'PYTHONPATH'):
                self.assertNotIn(key, env)
            self.assertEqual(env['HTTPS_PROXY'], 'http://proxy.invalid:8080')
            self.assertTrue(Path(env['PYTHONPYCACHEPREFIX']).is_relative_to(Path(tmp)))

    def test_each_module_has_its_own_receipt_lock(self):
        git_dir = runner.subprocess.CompletedProcess(['git'], 0, stdout='.git\n', stderr='')
        with tempfile.TemporaryDirectory() as tmp, \
                patch.object(runner, 'ROOT', Path(tmp)), \
                patch.object(runner.subprocess, 'run', return_value=git_dir):
            first = runner.module_lock_path('api-http-readiness')
            same = runner.module_lock_path('api-http-readiness')
            other = runner.module_lock_path('jwt-security-http')
        self.assertEqual(first, same)
        self.assertNotEqual(first, other)
        self.assertEqual(first.parent, other.parent)

    def test_receipt_json_is_published_atomically(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'receipt.json'
            payload = {'module': 'api-http-readiness', 'status': 'passed'}
            runner.write_json_atomic(path, payload)
            self.assertEqual(json.loads(path.read_text()), payload)
            self.assertEqual(list(Path(tmp).glob('.*.tmp')), [])

    def test_module_setup_failure_retains_failure_evidence_and_removes_scratch(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            evidence_root = root / 'evidence'
            scratch = root / 'scratch'
            scratch.mkdir()
            with patch.object(runner, 'EVIDENCE', evidence_root), \
                    patch.object(runner.tempfile, 'mkdtemp', return_value=str(scratch)), \
                    patch.object(runner, 'command_for', side_effect=RuntimeError('isolated setup failed')):
                passed, evidence = runner.run_module('release-artifacts', None)
                result = json.loads((evidence / 'result.json').read_text())
                receipt = runner.receipt_path(
                    'release-artifacts', 'source-tree', None, result['moduleSourceFingerprint']
                )

            self.assertFalse(passed)
            self.assertFalse(scratch.exists())
            self.assertEqual(result['status'], 'failed')
            self.assertEqual(result['exitCode'], 127)
            self.assertEqual(result['command'], [])
            self.assertIn('isolated setup failed', (evidence / 'module.log').read_text())
            self.assertFalse(receipt.exists())

    def test_module_runtime_overrides_and_evidence_are_private(self):
        with tempfile.TemporaryDirectory() as tmp, patch.dict(runner.os.environ, {
            'VJ_BIN': '/wrong/vj',
            'VJBLOG_ROOT': '/shared/database',
            'VJBLOG_NATIVE_ARTIFACT_TIMING_FILE': '/shared/timing.json',
            'VJ_ARTIFACT_ROOT': '/ambient/producer',
        }):
            work = Path(tmp) / 'work'
            evidence = Path(tmp) / 'evidence'
            work.mkdir()
            evidence.mkdir()
            root = Path(tmp) / 'producer'
            command, env = runner.command_for('native-artifact-startup', work, root, evidence)
            self.assertEqual(command[0:3], ['bash', '-c', 'npm --prefix "$1" run build:api && make check-vjblog-native-artifact-startup'])
            self.assertEqual(Path(command[-1]), work / 'vjblog')
            self.assertEqual(Path(env['VJBLOG_PACKAGE_ROOT']), work / 'vjblog')
            self.assertEqual(Path(env['VJ_WORKSPACE_ROOT']), runner.ROOT)
            self.assertEqual(env['VJ_ARTIFACT_ROOT'], str(root))
            self.assertEqual(env['VJ_BIN'], str(root / 'bin/vj'))
            self.assertEqual(env['VJ_CANDIDATE_BIN'], str(root / 'bin/vj'))
            self.assertNotIn('VJBLOG_ROOT', env)
            self.assertEqual(env['VJBLOG_NATIVE_ARTIFACT_TIMING_FILE'], str(evidence / 'startup-timing.json'))
            self.assertNotEqual(env['HOME'], str(Path.home()))

    def test_frontend_fingerprint_ignores_unrelated_server_changes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            client = root / 'vjblog/client'
            server = root / 'vjblog/src'
            client.mkdir(parents=True)
            server.mkdir(parents=True)
            (client / 'App.tsx').write_text('initial client')
            (server / 'api.vj').write_text('initial server')

            def fingerprint():
                runner.sha256.cache_clear()
                runner.tree_fingerprint.cache_clear()
                return runner.module_fingerprint('react-client-build')

            with patch.object(runner, 'ROOT', root), \
                    patch.object(runner, 'MODULE_MAP', {'react-client-build': runner.ModuleSpec(
                        'react-client-build', 'client', (), ('vjblog/client',), None, False,
                        executor='react-client', executor_args=('build',)
                    )}), \
                    patch.object(runner, 'make_target_fingerprint', return_value=b'target'):
                initial = fingerprint()
                (server / 'api.vj').write_text('changed server')
                self.assertEqual(fingerprint(), initial)
                (client / 'App.tsx').write_text('changed client')
                self.assertNotEqual(fingerprint(), initial)

    def test_frontend_module_copy_does_not_share_dependencies_or_source(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            client = root / 'vjblog/client'
            (client / 'src').mkdir(parents=True)
            (client / 'node_modules/pkg').mkdir(parents=True)
            source_file = client / 'src/App.tsx'
            source_file.write_text('original')
            work_root = root / 'module-work'
            work_root.mkdir()
            with patch.object(runner, 'ROOT', root):
                copied = runner.prepare_client_copy(work_root)
            copied_file = copied / 'client/src/App.tsx'
            self.assertFalse((copied / 'client/node_modules').exists())
            copied_file.write_text('module change')
            self.assertEqual(source_file.read_text(), 'original')

    def test_native_build_modules_copy_package_before_writing_artifacts(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / 'vjblog'
            (source / 'scripts').mkdir(parents=True)
            (source / 'client/node_modules/pkg').mkdir(parents=True)
            (source / 'scripts/build-api.mjs').write_text('build entry')
            (source / '.vjbuild').mkdir()
            (source / '.vjbuild/shared-output').write_text('do not copy')
            (source / 'client/node_modules/pkg/index.js').write_text('do not copy')
            work = root / 'module-work'
            work.mkdir()
            with patch.object(runner, 'ROOT', root):
                copied = runner.prepare_vjblog_copy(work)
            self.assertEqual((copied / 'scripts/build-api.mjs').read_text(), 'build entry')
            self.assertFalse((copied / '.vjbuild').exists())
            self.assertFalse((copied / 'client/node_modules').exists())
            (copied / 'scripts/build-api.mjs').write_text('module-private change')
            self.assertEqual((source / 'scripts/build-api.mjs').read_text(), 'build entry')

    def test_module_receipt_must_match_all_acceptance_identity_fields(self):
        with tempfile.TemporaryDirectory() as tmp:
            evidence = Path(tmp)
            identity = 'aarch64-macos.ReleaseFast'
            producer = 'producer-sha'
            module_id = 'release-artifacts'
            with patch.object(runner, 'EVIDENCE', evidence):
                fingerprint = runner.module_fingerprint(module_id)
                identity, producer = runner.module_identity(module_id, None)
                receipt = runner.receipt_path(module_id, identity, producer, fingerprint)
                receipt.parent.mkdir(parents=True)
                payload = {
                    'schema': 'vjblog-ga-module-result/v1',
                    'runnerContractVersion': runner.RUNNER_CONTRACT_VERSION,
                    'module': module_id,
                    'status': 'passed',
                    'exitCode': 0,
                    'targetIdentity': identity,
                    'producerSha256': producer,
                    'moduleSourceFingerprint': fingerprint,
                }
                receipt.write_text(json.dumps(payload))
                self.assertEqual(runner.accepted_modules(None), (module_id,))
                payload['producerSha256'] = 'different-producer'
                receipt.write_text(json.dumps(payload))
                self.assertFalse(runner.receipt_is_current(module_id, identity, producer))


if __name__ == '__main__':
    unittest.main()
