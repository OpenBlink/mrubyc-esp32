import argparse
import json
import os
import re
import subprocess
from urllib.parse import urlencode
from urllib.request import Request, urlopen

REGISTRY = "https://components.espressif.com"
STAGING_REGISTRY = "https://components-staging.espressif.com"
PRODUCTION_NAMESPACE = "openblink"


def main(argv=None):
    parser = argparse.ArgumentParser()
    parser.add_argument("--staging", action="store_true")
    parser.add_argument("--namespace", help="Registry namespace (required for staging)")
    parser.add_argument("archive")
    args = parser.parse_args(argv)

    if args.staging:
        if args.namespace is None:
            parser.error("--staging requires --namespace")
        if not re.fullmatch(r"[a-z0-9][a-z0-9_-]*", args.namespace):
            parser.error("invalid staging namespace")
        namespace = args.namespace
        registry = STAGING_REGISTRY
    else:
        if args.namespace not in (None, PRODUCTION_NAMESPACE):
            parser.error(f"production namespace must be {PRODUCTION_NAMESPACE}")
        namespace = PRODUCTION_NAMESPACE
        registry = REGISTRY

    url = os.environ["ACTIONS_ID_TOKEN_REQUEST_URL"]
    request = Request(
        f"{url}&{urlencode({'audience': registry})}",
        headers={"Authorization": f"Bearer {os.environ['ACTIONS_ID_TOKEN_REQUEST_TOKEN']}"},
    )
    with urlopen(request, timeout=10) as response:
        token = json.load(response)["value"]
    print(f"::add-mask::{token}", flush=True)
    command = [
        "compote", "component", "upload", "--namespace", namespace,
        "--name", "mrubyc-esp32", "--archive", args.archive,
    ]
    subprocess.run(
        command,
        env={**os.environ, "IDF_COMPONENT_API_TOKEN": token, "IDF_COMPONENT_REGISTRY_URL": registry},
        check=True,
    )


if __name__ == "__main__":
    main()
