import re
import subprocess
import sys


FRONTEND_TEST_PATH = "frontend/src/test/"
BACKEND_JAVA_TEST_PATH = "backend/src/test/java/"
BACKEND_TEST_RESOURCES_PATH = "backend/src/test/resources/"
FIRMWARE_TEST_PATH = "firmware/test/"
APPROVED_PATHS = (
    FRONTEND_TEST_PATH,
    BACKEND_JAVA_TEST_PATH,
    FIRMWARE_TEST_PATH,
)
TEST_DIRECTORIES = {"test", "tests", "__tests__"}
SOURCE_EXTENSIONS = (
    "cc", "cpp", "cxx", "go", "java", "js", "jsx", "mjs", "cjs",
    "rs", "ts", "tsx", "mts", "cts",
)
EXTENSIONS = "|".join(SOURCE_EXTENSIONS)
TEST_FILE_PATTERNS = (
    re.compile(rf"\.(?:test|spec)\.(?:{EXTENSIONS})$", re.IGNORECASE),
    re.compile(
        rf"(?:^|/)test[^/]*\.(?:{EXTENSIONS}|py)$",
        re.IGNORECASE,
    ),
    re.compile(rf"(?:^|/)[^/]+_test\.(?:{EXTENSIONS}|py)$", re.IGNORECASE),
    re.compile(r"(?:^|/)Test[^/]*\.java$", re.IGNORECASE),
    re.compile(r"(?:^|/)[^/]*(?:Test|Tests|TestCase)\.java$", re.IGNORECASE),
)
FRONTEND_SOURCE_EXTENSIONS = {
    "js", "jsx", "mjs", "cjs", "ts", "tsx", "mts", "cts",
}
ALL_SOURCE_EXTENSIONS = set(SOURCE_EXTENSIONS) | {"py"}
# This operational soak-test CLI is a tool, not a unit-test module.
NON_TEST_TOOL_PATHS = {"firmware/tools/soak_test.py"}


def is_test_file(path):
    if path in NON_TEST_TOOL_PATHS:
        return False
    if path.startswith(BACKEND_TEST_RESOURCES_PATH):
        return path.lower().endswith(".java") or any(
            pattern.search(path) for pattern in TEST_FILE_PATTERNS
        )

    parts = path.split("/")
    return (
        any(part.lower() in TEST_DIRECTORIES for part in parts)
        or any(pattern.search(path) for pattern in TEST_FILE_PATTERNS)
    )


def is_approved(path):
    return path.startswith(APPROVED_PATHS)


def test_source_extension(path):
    filename = path.rsplit("/", 1)[-1]
    if not any(
        path.startswith(test_path)
        for test_path in (FRONTEND_TEST_PATH, BACKEND_JAVA_TEST_PATH, FIRMWARE_TEST_PATH)
    ):
        return None

    extension = filename.rsplit(".", 1)[-1].lower()
    return extension if extension in ALL_SOURCE_EXTENSIONS else None


def has_canonical_test_name(path, extension):
    filename = path.rsplit("/", 1)[-1]
    if path.startswith(FRONTEND_TEST_PATH):
        return (
            extension in FRONTEND_SOURCE_EXTENSIONS
            and filename.endswith(f".test.{extension}")
        )
    if path.startswith(BACKEND_JAVA_TEST_PATH):
        return extension == "java" and filename.endswith("Test.java")
    if path.startswith(FIRMWARE_TEST_PATH):
        return (
            extension in {"cpp", "py"}
            and filename.startswith("test_")
            and filename.endswith(f".{extension}")
        )
    return False


def find_violations(paths):
    violations = []
    for path in paths:
        if not path:
            continue

        extension = test_source_extension(path)
        if extension and not has_canonical_test_name(path, extension):
            violations.append(
                (path, "does not follow its component's test filename convention")
            )
        elif is_test_file(path) and not is_approved(path):
            violations.append((path, "is outside its component's approved test path"))
    return sorted(violations)


def main():
    paths = subprocess.run(
        ["git", "ls-files", "-z"],
        check=True,
        stdout=subprocess.PIPE,
    ).stdout.decode().split("\0")
    violations = find_violations(paths)

    if violations:
        print("::error::Test sources must follow their component's filename convention and approved test path.")
        for path, reason in violations:
            print(f" - {path}: {reason}")
        return 1

    print("All tracked test sources follow their component's filename and path conventions.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
