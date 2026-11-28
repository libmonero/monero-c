"""The documents of the repository in the pages of the site.

A page of docs/guides/ includes a document of the repository with "::: include docs/<name>.md".
"""
import re
from pathlib import Path

from mkdocs.exceptions import PluginError
from mkdocs.structure.files import File

ROOT = Path(__file__).parent.parent.parent

INCLUDE = re.compile(r'^::: include (\S+)$', re.M)
ALERT = re.compile(r'^> \[!(\w+)\]\n((?:>.*\n?)*)', re.M)


def include(path):
    """A document of the repository, with the alerts of GitHub as admonitions."""
    source = ROOT / path
    if not source.is_file():
        raise PluginError(f'no document {path}')

    def admonition(match):
        body = [re.sub(r'^> ?', '', line) for line in match.group(2).strip('\n').split('\n')]
        return f'!!! {match.group(1).lower()}\n\n' + '\n'.join(f'    {line}'.rstrip() for line in '\n'.join(body).strip('\n').split('\n')) + '\n'

    return ALERT.sub(admonition, source.read_text())


def on_files(files, config):
    # the diagram of the home page, and the specification that the features of README.md link, from the one place that has them
    for uri, source in (('images/architecture.png', 'docs/architecture.png'), ('docs/monero-spec.pdf', 'docs/monero-spec.pdf')):
        files.append(File.generated(config, uri, abs_src_path=str(ROOT / source)))
    return files


def on_page_markdown(markdown, page, config, files):
    return INCLUDE.sub(lambda m: include(m.group(1)), markdown)
