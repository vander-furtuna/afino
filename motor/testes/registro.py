# takes the install and remove code out of afino.cpp and runs it against a pretend registry
import os, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__))
s = open(os.path.join(here, '../src/afino.cpp'), encoding='utf-8').read()

def cut(start, end):
    i = s.index(start)
    return s[i:s.index(end, i)]

parts = ['constexpr wchar_t kState[] = L"SOFTWARE\\\\AfinoTeste";\nextern const wchar_t kClsidText[];\n',
         cut('constexpr wchar_t kRender', 'std::string utf8'), cut('struct Key {', 'wstring upper('), cut('bool sameText(', 'wstring installFolder'),
         cut('wstring fxPath', 'const char* slotText'), 'bool deleteOpenKey(HKEY h) { return RegDeleteOpen(h); }\n',
         cut('// takes the effect out', 'bool anotherEffectNeedsSwitch'), cut('bool attach(', 'const GUID kClientIid')]
code = '\n'.join(parts)
for a, b in (('std::to_wstring', 'to16'), ('wstring', 'std::u16string'), ('wchar_t', 'char16_t'), ('L"', 'u"'), ("L'", "u'")):
    code = code.replace(a, b)
with tempfile.TemporaryDirectory() as d:
    open(os.path.join(d, 'trecho.inc'), 'w', encoding='utf-8').write(code)
    exe = os.path.join(d, 'registro')
    subprocess.run([sys.executable, '-m', 'ziglang', 'c++', '-std=c++20', '-O1', '-I', d, os.path.join(here, 'registro.cpp'), '-o', exe], check=True)
    sys.exit(subprocess.run([exe]).returncode)
