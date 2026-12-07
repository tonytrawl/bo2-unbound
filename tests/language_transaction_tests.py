from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'source/platform.cpp').read_text(encoding='utf-8')
a=source.index('bool invalidateLanguagePackages(');b=source.index('\nbool installCoreArchive(',a)
c=source.index('bool installMapArchive(');d=source.index('\n#include "local_package_platform.inc"',c)
with tempfile.TemporaryDirectory(prefix='hq-language-transaction-') as temporary:
    temporary=Path(temporary)
    (temporary/'language_transaction_impl.inc').write_text(source[a:b]+'\n'+source[c:d],encoding='utf-8')
    binary=temporary/'language-transaction-tests'
    subprocess.run(['c++','-std=c++20','-O2','-Wall','-Wextra','-Werror','-pthread','-I'+str(temporary),'-I'+str(root/'tests/fake_sdl'),'-I'+str(root/'include'),'-I'+str(root/'source'),str(root/'tests/language_transaction_tests.cpp'),str(root/'source/model.cpp'),str(root/'source/sha256.cpp'),'-lzip','-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True,timeout=60)
