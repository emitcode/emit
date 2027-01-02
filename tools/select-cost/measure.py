# measure.py <cmit> <dir> <version>,<version>... [targets]: what each version of `select-cost` built as <dir>/<version>
# spends on a function, parsing left out, in thousands of instructions: again and again, and the first time; and
# what it spends before the first function, in millions. Functions some version refuses are left out of all.
import os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
CMIT, DIR, VERSIONS = sys.argv[1], sys.argv[2], sys.argv[3].split(',')
TARGETS = sys.argv[4].split(',') if len(sys.argv) > 4 else ['power', 'hex', 'rv', 'b8']
TIMES = 10

def write(name, text):
    for order in ('little', 'big'):
        os.makedirs(f'{DIR}/fn/{order}', exist_ok=True)
        with open(f'{DIR}/fn/{order}/{name}.ir', 'w') as f:
            f.write(text if order == 'little' else text.replace('emit 1\n', 'emit 1\nmemory big\n', 1))

# A module a function: the C beside this file, and Power's corpus.
def functions():
    for c in ('kern', 'small'):
        text = subprocess.run([CMIT, '-O0', '--emit-ir', f'{HERE}/{c}.c', '-o', '/dev/stdout'], capture_output=True, text=True, check=True).stdout
        for fn in re.findall(r'(?ms)^func.*?^}\n', text):
            write(re.search(r'@(\w+)', fn).group(1), 'emit 1\n\n' + fn)
    corpus = open(f'{HERE}/../../power/org/emitcode/power/corpus.sysl').read()
    for name, params, result, body in re.findall(r'CorpusFn\("([^"]*)",\s*"([^"]*)",\s*"([^"]*)",\s*"([^"]*)"', corpus):
        lines = ''.join(f'    {l}\n' for l in body.split('\\n'))
        write('c-' + name, f'emit 1\nfunc @main({params})' + (f' -> {result}' if result else '') + ' {\n' + lines + '}\n')

def run(version, what, times, files):
    r = subprocess.run(['/usr/bin/time', '-l', f'{DIR}/{version}', what, str(times)] + files, capture_output=True, text=True, check=True)
    return int(re.search(r'(\d+)\s+instructions retired', r.stderr).group(1)), r.stdout

functions()
print('target files version    again and again     the first time   before the first')
for what in TARGETS:
    at = f"{DIR}/fn/{'big' if what == 'power' else 'little'}"
    files = [f'{at}/{f}' for f in sorted(os.listdir(at))]
    refused = {l.split()[2][:-1] for v in VERSIONS for l in run(v, what, 1, files)[1].splitlines() if l.startswith('refused')}
    files = [f for f in files if f not in refused]
    first = None
    for v in VERSIONS:
        spent = lambda w, n, fs: min(run(v, w, n, fs)[0] for _ in range(2))
        net = lambda n, fs: spent(what, n, fs) - spent('parse', n, fs)
        once, many, one = net(1, files), net(TIMES, files), net(1, files[:1])
        row = ((many - once) / (TIMES - 1) / len(files) / 1e3, (once - one) / (len(files) - 1) / 1e3, one / 1e6)
        first = first or row
        print(f'{what:6} {len(files):5} {v:8}' + ''.join(f'{x:10.1f} ({x / y:4.2f}x)' for x, y in zip(row, first)), flush=True)
