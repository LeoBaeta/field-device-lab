"""Conan deployer: writes a CycloneDX 1.6 SBOM of the libraries that ship in the device.

Used by tools/dependencies.py. Test libraries and build tools are left out.
"""

import json
import os

from conan.tools.sbom import cyclonedx_1_6


def deploy(graph, output_folder, **_):
    sbom = cyclonedx_1_6(graph.root.conanfile, name="field-device-lab")
    with open(os.path.join(output_folder, "sbom.cdx.json"), "w", encoding="utf-8") as file:
        json.dump(sbom, file, indent=2)
