# takes the install and remove code out of sistema.h and runs it against a pretend registry
import os, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__))
s = open(os.path.join(here, '../src/sistema.h'), encoding='utf-8').read()

def cut(start, end):
    i = s.index(start)
    return s[i:s.index(end, i)]

parts = ['extern const wchar_t kClsidText[];\nstruct { wstring state = L"SOFTWARE\\\\Afino"; } place;\n',
         cut('inline constexpr wchar_t kRender', 'inline std::string utf8'), cut('struct Key {', 'inline wstring upper('), cut('inline bool sameText(', '// what changes between'),
         cut('inline wstring fxPath', 'inline const char* slotText'), 'bool deleteOpenKey(HKEY h) { return RegDeleteOpen(h); }\n',
         cut('// takes the effect out', 'inline bool anotherEffectNeedsSwitch'), cut('inline bool attach(', 'inline const GUID kClientIid')]
code = '\n'.join(parts)
for a, b in (('std::to_wstring', 'to16'), ('wstring', 'std::u16string'), ('wchar_t', 'char16_t'), ('L"', 'u"'), ("L'", "u'")):
    code = code.replace(a, b)
with tempfile.TemporaryDirectory() as d:
    open(os.path.join(d, 'trecho.inc'), 'w', encoding='utf-8').write(code)
    exe = os.path.join(d, 'registro')
    subprocess.run([sys.executable, '-m', 'ziglang', 'c++', '-std=c++20', '-O1', '-I', d, os.path.join(here, 'registro.cpp'), '-o', exe], check=True)
    sys.exit(subprocess.run([exe]).returncode)
