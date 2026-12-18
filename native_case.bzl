"""Run one case against a packaged dbdcx extension."""

load("@rules_shell//shell:sh_test.bzl", "sh_test")

def native_case(name, extension, case, fixtures, runner = "tests/run_case.sh"):
    """Pass the SDK driver, component and case paths to a native test."""
    driver = "@dbdcx//packages/dbdcx-driver:dbdcx-driver"
    files = [driver, extension, case]
    sh_test(
        name = name,
        srcs = [runner],
        args = ["$(rootpath %s)" % f for f in files],
        data = files + fixtures,
        size = "small",
    )
