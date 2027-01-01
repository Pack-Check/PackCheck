import re
import subprocess
import sys


APPROVED_PATHS = (
    "frontend/src/test/",
    "backend/src/test/java/",
    "firmware/test/",
)
MAVEN_TEST_RESOURCES_PATH = "backend/src/test/resources/"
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
    re.compile(rf"(?:^|/)[^/]+_test\.({EXTENSIONS})$", re.IGNORECASE),
    re.compile(r"(?:^|/)Test[^/]*\.java$", re.IGNORECASE),
    re.compile(r"(?:^|/)[^/]*(?:Test|Tests|TestCase)\.java$", re.IGNORECASE),
)


def is_test_file(path):
    if path.startswith(MAVEN_TEST_RESOURCES_PATH):
        return any(pattern.search(path) for pattern in TEST_FILE_PATTERNS)

    parts = path.split("/")
    return (
        any(part.lower() in TEST_DIRECTORIES for part in parts)
        or any(pattern.search(path) for pattern in TEST_FILE_PATTERNS)
    )


def is_approved(path):
    return path.startswith(APPROVED_PATHS)


def main():
    paths = subprocess.run(
        ["git", "ls-files", "-z"],
        check=True,
        stdout=subprocess.PIPE,
    ).stdout.decode().split("\0")
    violations = sorted(
        path for path in paths if path and is_test_file(path) and not is_approved(path)
    )

    if violations:
        print("::error::Automated tests must be located under their approved component test paths.")
        for path in violations:
            print(f" - {path}")
        return 1

    print("All tracked test files are under approved component test paths.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
