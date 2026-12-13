"""Conan deployer: describes the libraries that ship in the device.

Writes sbom.cdx.json (CycloneDX 1.6) and licences/<library>/ with each library's licence
texts. Used by tools/dependencies.py. Test libraries and build tools are left out.
"""

import json
import os
import shutil

from conan.tools.sbom import cyclonedx_1_6


def deploy(graph, output_folder, **_):
    sbom = cyclonedx_1_6(graph.root.conanfile, name="field-device-lab")
    with open(os.path.join(output_folder, "sbom.cdx.json"), "w", encoding="utf-8") as file:
        json.dump(sbom, file, indent=2)

    for dependency in graph.root.conanfile.dependencies.host.values():
        source = os.path.join(dependency.package_folder, "licenses")
        if os.path.isdir(source):
            shutil.copytree(source, os.path.join(output_folder, "licences", dependency.ref.name),
                            dirs_exist_ok=True)
