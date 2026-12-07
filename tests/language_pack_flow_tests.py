from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'source/map_pack_flow.hpp').read_text(encoding='utf-8')
a=source.index('std::string installedMapVersion(')
b=source.index('\nunsigned installedMapUpdateCount(',a)
with tempfile.TemporaryDirectory(prefix='hq-language-flow-') as temporary:
    temporary=Path(temporary)
    (temporary/'language_installed_version.inc').write_text(source[a:b],encoding='utf-8')
    binary=temporary/'language-flow-tests'
    subprocess.run(['c++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-I'+str(temporary),'-I'+str(root/'include'),'-I'+str(root/'source'),str(root/'tests/language_pack_flow_tests.cpp'),str(root/'source/model.cpp'),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True,timeout=30)
