import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from urllib.parse import parse_qs, urlsplit

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import upload_package


class UploadRouting(unittest.TestCase):
    def test_upload_command_and_oidc_audience(self):
        for flags, namespace, registry in (
            ([], "openblink", "https://components.espressif.com"),
            (["--staging", "--namespace", "uist1idrju3i"], "uist1idrju3i",
             "https://components-staging.espressif.com"),
        ):
            with (
                self.subTest(namespace=namespace),
                patch.dict(os.environ, {
                    "ACTIONS_ID_TOKEN_REQUEST_URL": "https://oidc.example.invalid?request=1",
                    "ACTIONS_ID_TOKEN_REQUEST_TOKEN": "request-token",
                }, clear=True),
                patch.object(upload_package, "urlopen", return_value=io.StringIO('{"value":"test-token"}')) as oidc,
                patch.object(upload_package.subprocess, "run") as compote,
                contextlib.redirect_stdout(io.StringIO()),
            ):
                upload_package.main([*flags, "component.tgz"])
                url = urlsplit(oidc.call_args.args[0].full_url)
                self.assertEqual(parse_qs(url.query), {"request": ["1"], "audience": [registry]})
                compote.assert_called_once_with(
                    ["compote", "component", "upload", "--namespace", namespace,
                     "--name", "mrubyc-esp32", "--archive", "component.tgz"],
                    env={**os.environ, "IDF_COMPONENT_API_TOKEN": "test-token",
                         "IDF_COMPONENT_REGISTRY_URL": registry},
                    check=True,
                )

    def test_invalid_arguments_fail_before_oidc(self):
        for flags, error in (
            (["--staging"], "--staging requires --namespace"),
            (["--staging", "--namespace", "owner/name"], "invalid staging namespace"),
            (["--namespace", "uist1idrju3i"], "production namespace must be openblink"),
        ):
            with (
                self.subTest(flags=flags),
                patch.object(upload_package, "urlopen") as oidc,
                contextlib.redirect_stderr(io.StringIO()) as stderr,
                self.assertRaises(SystemExit) as exc,
            ):
                upload_package.main([*flags, "component.tgz"])
            self.assertEqual(exc.exception.code, 2)
            self.assertIn(error, stderr.getvalue())
            oidc.assert_not_called()


class SmokeRouting(unittest.TestCase):
    def test_copied_manifest_and_resolved_source(self):
        registry = "https://components-staging.espressif.com"
        namespace = "test-staging"
        component = f"{namespace}/mrubyc-esp32"
        version = "3.4.1~1"
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory)
            original = project / "examples/hello"
            original.parent.mkdir()
            shutil.copytree(ROOT / "examples/hello", original)
            manifest = original / "main/idf_component.yml"
            original_content = manifest.read_bytes()

            idf = project / "idf.py"
            idf.write_text(
                """#!/usr/bin/env bash
set -euo pipefail
[[ $# == 5 && $1 == -C && $3 == -D && $4 == IDF_TARGET=esp32 && $5 == build ]]
cp "$2/main/idf_component.yml" resolved-manifest.yml
printf '%s\n' "$TEST_LOCK" > "$2/dependencies.lock"
""",
                encoding="utf-8",
            )
            idf.chmod(0o755)

            for lock_name, lock_version, source, success in (
                (component, version, f'{{type: service, registry_url: "{registry}/"}}', True),
                (component, version, '{type: service, registry_url: "https://components.espressif.com"}', False),
                (component, version, '{type: local, path: "../mrubyc-esp32"}', False),
                ("openblink/mrubyc-esp32", version, f'{{type: service, registry_url: "{registry}"}}', False),
                (component, "3.4.1", f'{{type: service, registry_url: "{registry}"}}', False),
            ):
                with self.subTest(lock_name=lock_name, lock_version=lock_version, source=source):
                    result = subprocess.run(
                        ["bash", str(ROOT / "tools/smoke_registry.sh"), namespace, version],
                        cwd=project,
                        env={
                            **os.environ,
                            "PATH": f"{project}{os.pathsep}{os.environ['PATH']}",
                            "TEST_LOCK": f'dependencies:\n  {lock_name}:\n    version: "{lock_version}"\n    source: {source}',
                        },
                        capture_output=True,
                        text=True,
                        check=False,
                    )
                    self.assertEqual(
                        (project / "resolved-manifest.yml").read_text(encoding="utf-8"),
                        f'dependencies:\n  {component}:\n    version: "=={version}"\n    registry_url: "{registry}"\n',
                    )
                    self.assertEqual(manifest.read_bytes(), original_content)
                    if success:
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertIn(f"Verified {component} =={version} from {registry}", result.stdout)
                    else:
                        self.assertNotEqual(result.returncode, 0)
                        self.assertIn(f"Expected {component} =={version} from {registry}", result.stderr)


if __name__ == "__main__":
    unittest.main(verbosity=2)
