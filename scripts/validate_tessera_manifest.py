#!/usr/bin/env python3
"""Validate the Filmix manifest against the Tessera API level we support."""

from __future__ import annotations

import os
import re
import sys
from pathlib import Path

import yaml


MANIFEST_PATH = Path("tessera-plugin.yaml")
SUPPORTED_TESSERA_API = "0.12"
VERSION_PATTERN = re.compile(r"^\\d+\\.\\d+\\.\\d+$")
HOST_LABEL_PATTERN = re.compile(r"^[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?$")


def fail(message: str) -> None:
    print(f"::error::{message}")
    raise SystemExit(1)


def is_public_hostname(value: object) -> bool:
    if not isinstance(value, str) or not value or len(value) > 253:
        return False
    if value == "*" or "://" in value or "/" in value or ":" in value:
        return False
    labels = value.rstrip(".").split(".")
    return (
        len(labels) >= 2
        and all(HOST_LABEL_PATTERN.fullmatch(label) for label in labels)
    )


def main() -> None:
    if not MANIFEST_PATH.is_file():
        fail(f"Missing {MANIFEST_PATH}")

    try:
        manifest = yaml.safe_load(MANIFEST_PATH.read_text(encoding="utf-8"))
    except yaml.YAMLError as exc:
        fail(f"Invalid YAML in {MANIFEST_PATH}: {exc}")

    if not isinstance(manifest, dict):
        fail("Manifest root must be a YAML mapping")

    version = manifest.get("version")
    if not isinstance(version, str) or not VERSION_PATTERN.fullmatch(version):
        fail("Manifest version must be a quoted semantic version such as '0.1.28'")

    api = manifest.get("api")
    if not isinstance(api, str) or api != SUPPORTED_TESSERA_API:
        fail(
            f"Unsupported Tessera plugin API {api!r}; "
            f"this project must remain on API {SUPPORTED_TESSERA_API!r}"
        )

    tiles = manifest.get("tiles")
    if not isinstance(tiles, list) or not tiles:
        fail("Manifest must define at least one tile")

    for tile_index, tile in enumerate(tiles):
        if not isinstance(tile, dict):
            fail(f"tiles[{tile_index}] must be a mapping")
        options = tile.get("options", [])
        if not isinstance(options, list):
            fail(f"tiles[{tile_index}].options must be a list")
        option_ids: set[str] = set()
        for option_index, option in enumerate(options):
            location = f"tiles[{tile_index}].options[{option_index}]"
            if not isinstance(option, dict):
                fail(f"{location} must be a mapping")
            option_id = option.get("id")
            if not isinstance(option_id, str) or not option_id:
                fail(f"{location} must have a non-empty id")
            if option_id in option_ids:
                fail(f"Duplicate tile option id {option_id!r} in tiles[{tile_index}]")
            option_ids.add(option_id)
            for forbidden in ("group", "secret"):
                if forbidden in option:
                    fail(
                        f"{location} contains unsupported field {forbidden!r}; "
                        "do not reintroduce it without confirming Tessera API support"
                    )

    permissions = manifest.get("permissions")
    if not isinstance(permissions, dict):
        fail("Manifest permissions must be a mapping")
    network = permissions.get("network")
    if not isinstance(network, list) or not network:
        fail("permissions.network must be a non-empty list of explicit hostnames")
    invalid_hosts = [host for host in network if not is_public_hostname(host)]
    if invalid_hosts:
        fail(
            "permissions.network contains invalid or wildcard hostnames: "
            + ", ".join(repr(host) for host in invalid_hosts)
        )

    release_tag = os.environ.get("RELEASE_TAG", "").strip()
    ref_type = os.environ.get("GITHUB_REF_TYPE", "")
    ref_name = os.environ.get("GITHUB_REF_NAME", "")
    tag = release_tag or (ref_name if ref_type == "tag" else "")
    if tag:
        normalized_tag = tag.removeprefix("v")
        if normalized_tag != version:
            fail(
                f"Release tag {tag!r} does not match manifest version {version!r}"
            )

    print(
        "Tessera manifest is compatible: "
        f"version={version}, api={api}, "
        f"{len(network)} explicit network hostname(s), "
        f"{sum(len(tile.get('options', [])) for tile in tiles)} tile option(s)."
    )


if __name__ == "__main__":
    main()
