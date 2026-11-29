# Developer setup

## Platform support

| Environment | Current use |
| --- | --- |
| Linux | Existing CLI/runtime target; recovered build/test baseline linked below |
| Windows native | Source and docs development now; runtime port is planned |
| Windows with a Linux environment | Optional way to work on Linux runtime code; not proof of native Windows support |
| macOS | Not established by this audit |

On this workstation, Git, GitHub CLI, Node.js, CMake and a MinGW toolchain were
already installed. WSL was not installed during the audit. No OS environment is
silently installed by these instructions.

## Get the source

```sh
gh auth status
gh repo clone diofteso/smoframework
cd smoframework
```

Already cloned? Use `git fetch origin` and inspect `git status` before switching
branches. The active workstation uses `dotlinux26`; every contributor uses their
own account. No token belongs in a repository file.

## Linux runtime development

The build requests CMake 3.20+, C++20, a C compiler/assembler, Git, and OpenSSL 3
development headers. Other dependencies are fetched by CMake. Existing CI uses
GCC 11 / Clang 14 jobs; Debug/Release, sanitizers, static analysis and PQC-off
coverage pass at the [recorded baseline](../project/ci-status.md). Feature and
cross-process integration gaps remain in the [project status](../project/status.md).

For an Ubuntu environment with the required OpenSSL version:

```sh
sudo apt-get update
sudo apt-get install build-essential cmake ninja-build git libssl-dev python3
cmake -S . -B out/linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DWITH_PQC=ON
cmake --build out/linux-release --parallel
python3 scripts/run-ctest.py --build-dir out/linux-release
```

Use a fresh output directory for a different compiler, build type, or feature
configuration. CMake network access is required on the first configure. The
duplicate liboqs declaration has been removed: the enabled wrapper selects
`0.16.0`, and `WITH_PQC=OFF` bypasses it. Coverage CI checks that a fresh disabled
build does not create liboqs dependency directories. See [CI evidence](../project/ci-status.md).

Use a separate directory to exercise the disabled dependency configuration:

```sh
cmake -S . -B out/linux-no-pqc -G Ninja -DCMAKE_BUILD_TYPE=Debug -DWITH_PQC=OFF
cmake --build out/linux-no-pqc --parallel
python3 scripts/run-ctest.py --build-dir out/linux-no-pqc
```

Some CLI enrollment/daemon paths still select the PQC suite explicitly. A passing
disabled build does not establish that every CLI command works without PQC, and
the runtime must not silently downgrade its cryptographic policy.

CI/CD remains the shared runtime verification path. Windows contributors do not
need to make the existing POSIX runtime compile locally to improve the docs or
begin a reviewed platform abstraction change.
See [test scopes and evidence](./testing.md) for inventory validation, separate
SMO/dependency reports, and limits on what passing tests establish.

## Documentation on this Windows machine

Node.js 22+ is required. Run from the repository root:

```powershell
.\scripts\setup-docs.ps1 -LibraryRoot D:\LIB
npm.cmd run check --prefix docs
npm.cmd run dev --prefix docs
```

The setup script installs the docs toolchain under
`D:\LIB\smoframework\docs-toolchain`, keeps npm cache/temp data there too, and
links `docs/node_modules` to that location. Existing tools stay where installed.
`D:\LIB` is workstation state and is never committed.

For Linux or ordinary CI:

```sh
npm ci --prefix docs
npm run check --prefix docs
npm run build --prefix docs
npm run preview --prefix docs
```

## First task

Read [architecture](../guide/architecture.md), [API maturity](../api/index.md) and
[status](../project/status.md). Pick one item from the [roadmap](../project/roadmap.md),
update `main`, and record validation evidence in the commit/handoff.
