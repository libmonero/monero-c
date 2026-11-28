"""Render the functions of the API pages from the headers and the example files.

A page of docs/api/ names a function and the data model of each of its JSON parameters:

    ::: monero_daemon_get_tx
        out_json: [Blocks of txs](data-model/daemon-transactions.md#blocks-of-txs)

The signature and the texts come from the header, and the JSON from examples/<function>.<parameter>[.<variant>].json.
Links are written from the docs folder. Other lines of the block:

    note: a sentence to show under the signature
    illustrative: <parameter>    the example was written from the model, and not captured from a node
    no-example: <parameter>      there is no example, and the note says why
    examples-of: <function>      show the examples of the parameters of another function

A page of docs/guides/ includes a document of the repository with "::: include docs/<name>.md".

The build fails if a function with a JSON parameter is not in the pages, or if an example is not shown.
"""
import posixpath
import re
from pathlib import Path

from mkdocs.exceptions import PluginError
from mkdocs.structure.files import File

HERE = Path(__file__).parent
ROOT = HERE.parent.parent
EXAMPLES = HERE / 'examples'
HEADERS = ('src/common/monero_c_rpc_connection.h', 'src/daemon/monero_c_daemon.h', 'src/utils/monero_c_utils.h',
           'src/wallet/monero_c_wallet.h')

DECLARATION = re.compile(r'/\*\*((?:(?!\*/).)*)\*/\s*\n((?:MONERO_EXPORT [^;]*?|typedef \w+ \(\*)(monero_\w+)\)?\([^;]*\);)', re.S)
DIRECTIVE = re.compile(r'^::: (monero_\w+)\n((?:    .*\n?)*)', re.M)
INCLUDE = re.compile(r'^::: include (\S+)$', re.M)
ALERT = re.compile(r'^> \[!(\w+)\]\n((?:>.*\n?)*)', re.M)

functions = {}
documented = {}
shown = set()


def json_parameters(declaration):
    """The names of the parameters of a declaration that are JSON."""
    arguments = declaration[declaration.rindex('(') + 1:declaration.rindex(')')]
    names = [argument.split()[-1].lstrip('*') for argument in arguments.split(',') if argument.strip()]
    return [name for name in names if 'json' in name]


def parse_comment(comment):
    """Split a Doxygen comment into its description, its parameters and its return value."""
    description, parameters, returns = [], [], []
    current = description
    for line in comment.split('\n'):
        line = re.sub(r'^\s*\* ?', '', line).rstrip()
        tag = re.match(r'@(\w+)\s*(.*)', line)
        if not tag:
            current.append(line.strip() if current is not description else line)
        elif tag.group(1) == 'param':
            name, text = (tag.group(2).split(' ', 1) + [''])[:2]
            current = [text]
            parameters.append((name, current))
        elif tag.group(1) == 'return':
            current = returns
            current.append(tag.group(2))
        elif tag.group(1) == 'par':
            current = description
            current += ['', f'**{tag.group(2)}**', '']
        else:
            raise PluginError(f'hooks.py does not read @{tag.group(1)}')
    return description, [(name, ' '.join(filter(None, text))) for name, text in parameters], ' '.join(filter(None, returns))


def signature(declaration):
    """The declaration of a header, with one parameter on each line when it is long."""
    declaration = declaration.replace('MONERO_EXPORT ', '')
    if len(declaration) <= 80:
        return declaration
    head, arguments = declaration[:-2].rsplit('(', 1)
    return head + '(\n    ' + ',\n    '.join(a.strip() for a in arguments.split(',')) + ');'


def code(text):
    """Put the JSON and the names of a text of a header in code spans, as Markdown reads them."""
    parts, index = [], 0
    while index < len(text):
        if text[index] == '{':
            depth, end = 0, index
            for end in range(index, len(text)):
                depth += {'{': 1, '}': -1}.get(text[end], 0)
                if depth == 0:
                    break
            if depth == 0:
                parts.append(f'`{text[index:end + 1]}`')
                index = end + 1
                continue
        name = re.compile(r'monero_\w+(\(\))?').match(text, index)
        if name and (index == 0 or not (text[index - 1].isalnum() or text[index - 1] in '_/')):
            parts.append(f'`{name.group(0)}`')
            index = name.end()
            continue
        parts.append({'<': '&lt;', '>': '&gt;'}.get(text[index], text[index]))
        index += 1
    return ''.join(parts)


def paragraphs(lines):
    """Join the lines of a description, and keep its lists."""
    out, text = [], []

    def flush():
        if text:
            out.append(code(' '.join(text)))
            text.clear()

    in_list = False
    for line in lines:
        stripped = line.strip()
        if not stripped:
            flush()
            out.append('')
            in_list = False
        elif stripped.startswith('- '):
            flush()
            if not in_list:
                out.append('')
            out.append(code(stripped))
            in_list = True
        elif in_list and line.startswith(' '):
            out[-1] += ' ' + code(stripped)
        else:
            if in_list:
                out.append('')
                in_list = False
            text.append(stripped)
    flush()
    return '\n'.join(out).strip()


def example_files(function, parameter):
    """The examples of a parameter, as (variant, path). The one with no variant comes first."""
    stem = f'{function}.{parameter}'
    found = []
    for path in sorted(EXAMPLES.glob(f'{stem}*.json')):
        rest = path.name[len(stem):-len('.json')]
        if rest == '' or rest.startswith('.'):
            found.append((rest.lstrip('.'), path))
    return found


def fenced(path, indent=''):
    shown.add(path.name)
    lines = ['```json', *path.read_text().rstrip('\n').split('\n'), '```']
    return '\n'.join(indent + line for line in lines)


def relative_links(text, page):
    """Turn a link from the docs folder into one from the folder of the page."""
    folder = posixpath.dirname(page)
    return re.sub(r'\]\((?!https?://|#)([^)#]+)(#[^)]*)?\)',
                  lambda m: f']({posixpath.relpath(m.group(1), folder or ".")}{m.group(2) or ""})', text)


def render(name, options, page):
    if name not in functions:
        raise PluginError(f'{page}: {name} is not a documented function of the headers')
    if name in documented:
        raise PluginError(f'{name} is in {documented[name]} and in {page}')
    documented[name] = page
    declaration, comment = functions[name]
    description, parameters, returns = parse_comment(comment)
    wanted = json_parameters(declaration)

    models, notes, illustrative, no_example, source = {}, [], set(), set(), name
    for line in filter(str.strip, options.split('\n')):
        key, _, value = line.strip().partition(': ')
        if key == 'note':
            notes.append(value)
        elif key == 'illustrative':
            illustrative.add(value)
        elif key == 'no-example':
            no_example.add(value)
        elif key == 'examples-of':
            source = value
        elif key in wanted:
            models[key] = value
        else:
            raise PluginError(f'{page}: {name} has no JSON parameter {key}')
    if set(models) != set(wanted):
        raise PluginError(f'{page}: {name} needs a line for each of {wanted}')

    out = [f'### `{name}` {{ #{name} }}', '', paragraphs(description), '', '```c', signature(declaration), '```', '']
    for note in notes:
        out += [relative_links(note, page), '']
    if parameters:
        out += ['| Parameter | Description |', '| --- | --- |']
        out += [f'| `{parameter}` | {code(text).replace("|", chr(92) + "|")} |' for parameter, text in parameters]
        out.append('')
    if returns:
        out += [f'**Returns** {code(returns)}', '']

    for parameter in wanted:
        if parameter.startswith('out_'):
            direction = 'Output'
        elif declaration.startswith('typedef'):
            direction = 'Payload'
        else:
            direction = 'Input'
        out += [f'**{direction}** `{parameter}`: {relative_links(models[parameter], page)}', '']
        examples = example_files(source, parameter)
        if bool(examples) == (parameter in no_example):
            raise PluginError(f'{page}: {name} {parameter} ' + ('has examples and no-example' if examples else 'has no example'))
        if parameter in illustrative:
            out += ['*Illustrative: written from the model, not captured from a node.*', '']
        if len(examples) == 1:
            out += [fenced(examples[0][1]), '']
        else:
            for variant, path in examples:
                out += [f'=== "{(variant or "default").replace("-", " ").capitalize()}"', '', fenced(path, '    '), '']
    return '\n'.join(out) + '\n'


def include(path):
    """A document of the repository, with the alerts of GitHub as admonitions."""
    source = ROOT / path
    if not source.is_file():
        raise PluginError(f'no document {path}')

    def admonition(match):
        body = [re.sub(r'^> ?', '', line) for line in match.group(2).strip('\n').split('\n')]
        return f'!!! {match.group(1).lower()}\n\n' + '\n'.join(f'    {line}'.rstrip() for line in '\n'.join(body).strip('\n').split('\n')) + '\n'

    return ALERT.sub(admonition, source.read_text())


def on_config(config):
    functions.clear()
    documented.clear()
    shown.clear()
    for header in HEADERS:
        for comment, declaration, name in DECLARATION.findall((ROOT / header).read_text()):
            functions[name] = (declaration, comment)
    return config


def on_files(files, config):
    # the diagram of the home page, and the specification that the features of README.md link, from the one place that has them
    for uri, source in (('images/architecture.png', 'docs/architecture.png'), ('docs/monero-spec.pdf', 'docs/monero-spec.pdf')):
        files.append(File.generated(config, uri, abs_src_path=str(ROOT / source)))
    return files


def on_page_markdown(markdown, page, config, files):
    uri = page.file.src_uri
    shown.update(re.findall(r'--8<-- "docs/mkdocs/examples/([^"]+)"', markdown))
    markdown = INCLUDE.sub(lambda m: include(m.group(1)), markdown)
    return DIRECTIVE.sub(lambda m: render(m.group(1), m.group(2), uri), markdown)


def on_post_build(config):
    # every declaration with JSON, so that a new function with no comment is found too
    declared = set()
    for header in HEADERS:
        for line in (ROOT / header).read_text().split('\n'):
            match = re.match(r'(?:MONERO_EXPORT .*?|typedef \w+ \(\*)(monero_\w+)\)?\(.*\);', line)
            if match and json_parameters(line):
                declared.add(match.group(1))
    missing = sorted(declared - set(documented))
    unused = sorted({path.name for path in EXAMPLES.glob('*.json')} - shown)
    problems = []
    if missing:
        problems.append('functions with JSON that no page of docs/api/ has: ' + ', '.join(missing))
    if unused:
        problems.append('examples that no page shows: ' + ', '.join(unused))
    if problems:
        raise PluginError('. '.join(problems))
