"""Run the host and website checks on the selected source-review tree.
No private memory, installation, network, SDK execution or publication.
"""
import json
from pathlib import Path
import sys
import tempfile
from check_project import ROOT, run, binary, verify_test_inventory, check_simulator, check_wire_inspector


def main():
    with tempfile.TemporaryDirectory(prefix='meshable-public-host-') as temporary:
        build = Path(temporary)/'build'
        run(['cmake', '-S', ROOT, '-B', build, '-DCMAKE_BUILD_TYPE=Release'])
        run(['cmake', '--build', build, '--parallel', '4'])
        result = run(['ctest', '--test-dir', build, '--show-only=json-v1'], capture_output=True, text=True)
        verify_test_inventory(json.loads(result.stdout))
        run(['ctest', '--test-dir', build, '--no-tests=error', '--output-on-failure'])
        run([binary(build, 'dualmesh_simulator')])
        check_simulator(binary(build, 'meshable_pager_simulator'))
        check_wire_inspector(binary(build, 'meshable_frame_inspector'))
        if sys.platform.startswith('linux'):
            for target in ('test_sealed_workspace', 'test_native_sealed_workspace'):
                run([sys.executable, ROOT/'tools/check_checkpoint_oracle.py', binary(build, target)])
        run([sys.executable, ROOT/'tools/check_manual_examples.py', binary(build, 'meshable_pager_simulator')])
        run([sys.executable, ROOT/'tools/check_tour.py', binary(build, 'meshable_pager_simulator')])
    run([sys.executable, '-m', 'unittest', 'discover', '-s', 'tests', '-v'], ROOT/'backend')
    for script in ('check_installer.js', 'check_file.js', 'check_flash_plan.js', 'check_manual.js', 'check_support.js', 'check_learn.js', 'check_deployment_check.js'):
        run(['node', ROOT/'backend/tests'/script])
    print('Selected host and website checks passed; no SDK, private ledger, browser or physical proof.')


if __name__ == '__main__':
    main()
