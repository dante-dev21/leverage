# Setup

Both developers need the same engine version.

| Tool | Version | Notes |
|---|---|---|
| Unreal Engine | 5.9.x | Epic launcher, Unreal Engine tab, Library |
| Visual Studio 2022 or its Build Tools | 17.14.4 or later in the 17.14 series | Workload "Desktop development with C++", with Windows SDK 10.0.22621 or later |
| Git | Any recent version | |
| Git LFS | 3.8.1 or later | `winget install GitHub.GitLFS` |

UE 5.9 refuses early MSVC 14.44 compilers (before 14.44.35211). If the build complains about a banned toolchain, update Visual Studio from the Visual Studio Installer.

## First run

1. Run `git lfs install` once per PC, **before** cloning.
2. Clone the repository.
3. Run `powershell -ExecutionPolicy Bypass -File Scripts\Build.ps1`.
4. Run `powershell -ExecutionPolicy Bypass -File Scripts\Test.ps1`. On `main` everything should pass. On a branch that is still a draft, its pull request names the tests that are known to fail.
5. Run `powershell -ExecutionPolicy Bypass -File Scripts\Edit.ps1` and press Play.

If UE 5.9 is not found, set the `LEVERAGE_UE` environment variable to the folder that contains `Engine`.
