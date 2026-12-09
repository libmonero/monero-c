# Contributing

## Commits

A commit message is one line, `<scope>: <what the change does>`, in lowercase and without a period:

```text
wallet: add monero_wallet_get_tx()
ci: keep one ccache entry per build, replacing it when main saves
docs: explain the ccache of the CI
```

The scope is the part of the repository that the change is about:

| Scope | For |
| --- | --- |
| `wallet`, `daemon`, `common`, `utils` | the library: `src/wallet`, `src/daemon`, `src/common`, `src/utils` |
| `abi` | the C ABI: the public headers, the exports, the ABI version |
| `tests` | the tests |
| `docs` | the docs, the README |
| `build` | CMake, the Makefile, `bin/` |
| `packaging` | the packages of `packaging/` (NuGet, Android, JVM, Dart, Apple) |
| `dotnet` | the C# tests and the .NET package |
| `ci` | the workflows of `.github` |
| `vscode` | the configuration of `.vscode` |
| `security` | a hardening or a fix of a vulnerability ([SECURITY.md](SECURITY.md)) |
| `version` | the version of a release: `version: bump to v0.1.1-alpha.1` |

A commit has one change: a fix and a refactoring are two commits. A message says what the change does, and why when it is not evident from
what it does.

## Pull requests

- To `main`, from a branch of your fork.
- The title is written as a commit; the description says what the change is for, in a few lines.
- One topic for each pull request: two unrelated changes are two pull requests.

## What CI checks

| Workflow | Runs on | What it does |
| --- | --- | --- |
| CI (`ci.yml`) | every push to `main`, every pull request but the ones of docs only, a tag `v*` | the library for Linux, macOS, Windows and Android, the checks of what it links and exports and of the hardening of the binaries (`library-checks.yml`), the packages, the unit tests on each platform and with the sanitizers, the tests against a regtest node and wallet RPC server, and the coverage; a tag makes the draft of the release, without the tests |
| Lint workflows (`lint-workflows.yml`) | the pushes and pull requests that change `.github` | actionlint and zizmor |
| Markdown (`markdown.yml`) | every push to `main`, every pull request | markdownlint on the Markdown files of git, with the rules of `.markdownlint-cli2.jsonc` |
| Spelling (`spelling.yml`) | every push to `main`, every pull request | codespell on the files of git; the words that are not typos are in `cSpell.words` of `.vscode/settings.json` |
| Links (`links.yml`) | every Monday, and the pull requests that change `lychee.toml` or `bin/check_links.sh` | lychee on the links to the web of the docs, the header and the READMEs (`lychee.toml`) |
| Pins (`pins.yml`) | every Monday, and the pull requests that change a build, the README or the pins | the versions of the dependencies that are fixed by hand: the files have the same one, and on Monday there is no newer release that is not in `bin/pins_held.txt` |
| Docs (`docs.yml`) | the pull requests that change `docs/`, a header, the README or the Makefile; called by CI on `main` | the strict build of the documentation site and of the Doxygen reference; on `main` it publishes them with the coverage report |
| Codacy | the end of each run of CI | sends the coverage to Codacy |
| Cleanup Caches (`cleanup-caches.yml`) | a pull request into `main` that is closed or merged | deletes the caches that the pull request made (see [docs/ci-ccache.md](docs/ci-ccache.md)) |

The tests of CI run on the libraries that the builds of the same run made, so they start when the build of their platform ends. The checks are not
required by GitHub: a maintainer merges a pull request once they pass. The cache of the builds is explained in [docs/ci-ccache.md](docs/ci-ccache.md), and a release in [RELEASING.md](RELEASING.md).

## Making a change to the ABI

A function of the library has its parts in more than one place:

1. **The header and the code**, in `src/<part>/monero_c_<part>.h` and `.cpp`: the declaration with its docstring (the reference of the API is
   made from the headers by Doxygen), and the implementation. A function returns an error code and keeps the message for
   `monero_last_error()`, as the others do.
2. **The exports**: the name goes in `tests/c/abi/monero_c.symbols`, the list of what the library exports, and nothing else is exported. The
   check of the symbols of `library checks` fails otherwise.
3. **The table of the arguments**: `python3 tests/c/generator/generate_argument_tests.py` rewrites `tests/c/unit/monero_c_arguments_table.h`,
   with which the unit tests call each function with a NULL in every position. `--check` fails when the table or the list of the exports
   differs from the headers.
4. **The tests**, in the file of its topic in `tests/c/unit` (no node needed) or in `tests/c/integration` (against the regtest network of
   `tests/c/integration/docker-compose.yml`).
5. **The ABI version**: a change of a function, a layout or an enum value raises the minor version until 1.0, and a fix that leaves them as
   they are the patch version ([RELEASING.md](RELEASING.md)). The tests pin the numbers, so a change of them is deliberate.
6. **The docs**: `CHANGELOG.md` for what a user has to know, and the pages of `docs/` when the behavior needs one. A function with a JSON
   parameter is also in the documentation site: a `::: <function>` block in a page of `docs/mkdocs/docs/api/`, an example in
   `docs/mkdocs/examples/` for each of those parameters (`docs/mkdocs/hooks.py` says how), and the fields of the JSON in
   `docs/mkdocs/docs/data-model/`. The build of the site fails without the block or the examples.

## Before a pull request

| Command | What it checks | When |
| --- | --- | --- |
| `make release-test` | builds the library and the tests in `build/`, and runs the unit tests | always |
| `make integration-test` | the integration tests against the regtest network of `tests/c/integration/docker-compose.yml`, which has to run (`DAEMON_URI` is the node) | a change of what talks to a daemon or a wallet |
| `make sanitizers` | the unit tests with ASan and UBSan, as in CI | a change of memory or threads |
| `python3 tests/c/generator/generate_argument_tests.py --check` | the table of the arguments and the list of the exports against the headers | a change of the headers |
| `./bin/docs.sh build` | the strict build of the documentation site, as in Docs | a change of the docs or of the headers |
| `./bin/check_codacy.sh` | the analysis of Codacy, with its CLI and an account (the head of the script says how to get them) | a change of the code |
| `./bin/lint_workflows.sh` | the workflows, with the actionlint and zizmor of CI | a change of `.github` |
| `./bin/check_links.sh` | the links to the web of the docs, the header and the READMEs, with the lychee of CI | a change of a link |
| `./bin/check_markdown.sh` | the Markdown files of git, with the markdownlint of CI (Node.js 22 or newer); `--fix` fixes what it can | a change of a `.md` file |
| `./bin/check_pins.py` | the versions of the dependencies that are fixed by hand, as Pins on Monday (`zstd`; `--offline` only that the files agree) | a change of a version of a dependency |
| `./bin/check_spelling.sh` | the spelling of the files of git, with the codespell of CI; `-w` fixes the typos with one correction | always |

The first build takes hours and builds one job at a time (`JOBS` of the Makefile); the next ones only what changed. CI runs all the checks on
the pull request, but on your machine they take a fraction of the time. The tasks of `.vscode/tasks.json` run the same commands.
