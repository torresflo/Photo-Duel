"""Updates the Qt part of a THIRD-PARTY-NOTICES.txt from the SBOMs of the Qt install.

Reads the Qt files of a deployed package (the CPack staging folder, the extracted ZIP or the
extracted AppImage usr/ folder), then rewrites in the notices file:
  - section 1: the Qt version and the list of shipped Qt files,
  - section 2: the third-party code built into those files, from <Qt>/sbom/*.spdx.json,
  - section 4: one license text per license used, keeping the texts already in the file and
    downloading the missing ones from the SPDX license list.
The header and section 3 (MinGW-w64 runtime or ICU) are kept as they are: the libraries of the
package that no Qt SBOM describes are listed so they can be checked by hand.

Usage: python tools/generate_third_party_notices.py <Qt install> <package folder> <notices file>
"""

import argparse
import json
import pathlib
import re
import sys
import urllib.request

SPDX_TEXT_URL = "https://raw.githubusercontent.com/spdx/license-list-data/main/text/{}.txt"
QT_LICENSE = "LGPL-3.0-only"
PUBLIC_DOMAIN_LICENSES = {"CC0-1.0", "blessing", "LicenseRef-SHA1-Public-Domain"}
# Dual-licensed components are shipped under the most permissive choice.
CHOSEN_LICENSES = {
    "FTL OR GPL-2.0-only": "FTL",
    "CC0-1.0 OR Apache-2.0": "CC0-1.0",
    "Apache-2.0 OR MIT": "MIT",
    "AFL-2.1 OR GPL-2.0-or-later": "AFL-2.1",
}
BUILD_SYSTEM_USAGE = "Qt usage: Used as part of the build system."


class BillOfMaterials:
    def __init__(self, qt_folder):
        self.packages = {}
        self.dependencies = {}
        self.owners_by_file_name = {}
        paths = sorted((qt_folder / "sbom").glob("*.spdx.json"))
        if not paths:
            sys.exit(f"No SBOM found in {qt_folder / 'sbom'}")
        for path in paths:
            self._load(json.loads(path.read_text(encoding="utf-8")))
        self.library_packages = {owner for name, owners in self.owners_by_file_name.items()
                                 if is_shared_library(name) for owner in owners}

    def _load(self, document):
        for package in document["packages"]:
            self.packages[package["SPDXID"]] = package
        file_names = {file["SPDXID"]: pathlib.PurePosixPath(file["fileName"]).name
                      for file in document.get("files", [])}
        for relationship in document["relationships"]:
            source = relationship["spdxElementId"].split(":")[-1]
            target = relationship["relatedSpdxElement"].split(":")[-1]
            if relationship["relationshipType"] == "CONTAINS" and target in file_names:
                self.owners_by_file_name.setdefault(file_names[target], set()).add(source)
            elif relationship["relationshipType"] == "DEPENDS_ON":
                self.dependencies.setdefault(source, []).append(target)

    def described_file_name(self, file_name):
        if file_name in self.owners_by_file_name:
            return file_name
        versioned = [name for name in self.owners_by_file_name if name.startswith(file_name + ".")]
        return versioned[0] if versioned else None

    def bundled_components(self, file_name):
        pending = list(self.owners_by_file_name[file_name])
        visited = set(pending)
        components = []
        while pending:
            for dependency in self.dependencies.get(pending.pop(), []):
                if dependency in visited or dependency not in self.packages:
                    continue
                visited.add(dependency)
                if self._is_third_party(dependency):
                    components.append(self.packages[dependency])
                    pending.append(dependency)
                elif self._is_static_qt_module(dependency):
                    pending.append(dependency)
        return [component for component in components if BUILD_SYSTEM_USAGE not in (component.get("comment") or "")]

    def qt_version(self, file_name):
        owner = next(iter(self.owners_by_file_name[file_name]))
        return self.packages[owner]["versionInfo"]

    def _is_third_party(self, package_id):
        return "-qt-3rdparty-" in package_id or "-qt-bundled-" in package_id

    def _is_static_qt_module(self, package_id):
        return "-qt-module-" in package_id and package_id not in self.library_packages


class ShippedQtFile:
    def __init__(self, label, described_name):
        self.label = label
        self.described_name = described_name


class NoticesDocument:
    def __init__(self, path):
        self.path = path
        self.lines = path.read_text(encoding="utf-8").splitlines()

    def section_range(self, number):
        start = next((index for index, line in enumerate(self.lines)
                      if line.startswith(f"{number}. ") and self._is_underlined(index, "-")), None)
        if start is None:
            sys.exit(f"Section {number} not found in {self.path}")
        following = [index for index in range(start + 1, len(self.lines))
                     if re.match(r"\d\. ", self.lines[index]) and self._is_underlined(index, "-")]
        return start, following[0] if following else len(self.lines)

    def replace_lines(self, start, end, new_lines):
        self.lines[start:end] = new_lines

    def license_texts(self):
        start, end = self.section_range(4)
        texts = {}
        current = None
        for index in range(start + 2, end):
            if self._is_underlined(index, "~"):
                current = self.lines[index]
                texts[current] = []
            elif current and not re.fullmatch(r"~+", self.lines[index]):
                texts[current].append(self.lines[index])
        return {license_id: "\n".join(text).strip("\n") for license_id, text in texts.items()}

    def save(self):
        self.path.write_text("\n".join(self.lines).rstrip("\n") + "\n", encoding="utf-8", newline="\n")

    def _is_underlined(self, index, character):
        if index + 1 >= len(self.lines) or not self.lines[index]:
            return False
        underline = self.lines[index + 1]
        return len(underline) == len(self.lines[index]) and re.fullmatch(re.escape(character) + "+", underline) is not None


def is_shared_library(file_name):
    return file_name.endswith((".dll", ".so")) or ".so." in file_name


def file_label(relative_path):
    label = relative_path.as_posix()
    return label.replace("/", "\\") if label.endswith(".dll") else label


def find_shipped_files(package_folder, bill):
    shipped_by_name = {}
    undescribed = []
    for path in sorted(package_folder.rglob("*")):
        if not path.is_file() or not is_shared_library(path.name):
            continue
        label = file_label(path.relative_to(package_folder))
        described_name = bill.described_file_name(path.name)
        if described_name is None:
            undescribed.append(label)
        elif described_name not in shipped_by_name or len(label) < len(shipped_by_name[described_name].label):
            shipped_by_name[described_name] = ShippedQtFile(label, described_name)
    shipped = sorted(shipped_by_name.values(), key=lambda file: (file.label.startswith("plugins"), file.label.lower()))
    return shipped, undescribed


def component_name(package):
    match = re.search(r"\n\s*Name: (.+)\n", package.get("comment") or "")
    return match.group(1).strip() if match else package["name"]


def display_name(package):
    name = component_name(package)
    version = package.get("versionInfo", "")
    if version and version not in ("unknown", "NOASSERTION") and not name.endswith(version):
        name += " " + version
    return name


def chosen_license(expression):
    parts = []
    for part in expression.split(" AND "):
        part = part.strip("() ")
        if " OR " in part:
            if part not in CHOSEN_LICENSES:
                sys.exit(f"Choose a license for '{part}' in CHOSEN_LICENSES")
            part = CHOSEN_LICENSES[part]
        parts.append(part)
    return " AND ".join(parts)


def collect_components(shipped, bill):
    components = {}
    for file in shipped:
        for package in bill.bundled_components(file.described_name):
            name = display_name(package)
            entry = components.setdefault(name, {"package": package, "files": []})
            if file.label not in entry["files"]:
                entry["files"].append(file.label)
    return dict(sorted(components.items(), key=lambda item: (component_name(item[1]["package"]).lower(), item[0].lower())))


def component_lines(name, entry):
    package = entry["package"]
    lines = [name, "  In: " + ", ".join(entry["files"]), "  License: " + chosen_license(package["licenseConcluded"])]
    copyright_text = package.get("copyrightText", "NOASSERTION")
    if copyright_text not in ("NOASSERTION", "NONE"):
        lines += ["  " + line for line in copyright_text.strip().splitlines() if line.strip()]
    location = package.get("downloadLocation", "NOASSERTION")
    if location not in ("NOASSERTION", "NONE"):
        lines.append("  Source: " + location)
    return lines + [""]


def used_licenses(components):
    licenses = set()
    for entry in components.values():
        licenses.update(chosen_license(entry["package"]["licenseConcluded"]).split(" AND "))
    return sorted(licenses - PUBLIC_DOMAIN_LICENSES)


def download_license_text(license_id):
    if license_id.startswith("LicenseRef-"):
        sys.exit(f"Add the text of {license_id} to section 4 by hand: it is not in the SPDX license list")
    print(f"Downloading the text of {license_id}")
    with urllib.request.urlopen(SPDX_TEXT_URL.format(license_id)) as response:
        return response.read().decode("utf-8").strip("\n")


def update_qt_section(document, shipped, version):
    start, end = document.section_range(1)
    old_version = document.lines[start].split()[-1]
    heading = f"1. Qt {version}"
    body = [line.replace(f"/{minor_version(old_version)}/", f"/{minor_version(version)}/").replace(old_version, version)
            for line in document.lines[start + 2:end]]
    body = ["Files: " + ", ".join(file.label for file in shipped) if line.startswith("Files: ") else line for line in body]
    document.replace_lines(start, end, [heading, "-" * len(heading)] + body)


def minor_version(version):
    return ".".join(version.split(".")[:2])


def update_third_party_section(document, components):
    start, end = document.section_range(2)
    lines = document.lines[start:start + 3]
    for name, entry in components.items():
        lines += component_lines(name, entry)
    document.replace_lines(start, end, lines)


def update_license_section(document, components):
    texts = document.license_texts()
    start, end = document.section_range(4)
    first_license = next(index for index in range(start + 2, end) if document.lines[index] in texts)
    lines = document.lines[start:first_license]
    for license_id in [QT_LICENSE] + used_licenses(components):
        text = texts[license_id] if license_id in texts else download_license_text(license_id)
        lines += [license_id, "~" * len(license_id), "", text, ""]
    document.replace_lines(start, end, lines)


def main():
    parser = argparse.ArgumentParser(description="Updates the Qt part of a THIRD-PARTY-NOTICES.txt from the SBOMs of the Qt install.")
    parser.add_argument("qt_folder", type=pathlib.Path, help="the Qt install, such as C:/Qt/6.11.1/mingw_64")
    parser.add_argument("package_folder", type=pathlib.Path, help="the deployed package, such as the CPack staging folder")
    parser.add_argument("notices_file", type=pathlib.Path, help="the THIRD-PARTY-NOTICES.txt to update")
    arguments = parser.parse_args()

    bill = BillOfMaterials(arguments.qt_folder)
    shipped, undescribed = find_shipped_files(arguments.package_folder, bill)
    if not shipped:
        sys.exit(f"No Qt file found in {arguments.package_folder}")
    components = collect_components(shipped, bill)
    document = NoticesDocument(arguments.notices_file)
    update_qt_section(document, shipped, bill.qt_version(shipped[0].described_name))
    update_third_party_section(document, components)
    update_license_section(document, components)
    document.save()
    print(f"{arguments.notices_file}: {len(shipped)} Qt files, {len(components)} third-party components")
    if undescribed:
        print("Not described by the Qt SBOMs, check that section 3 covers them: " + ", ".join(undescribed))


if __name__ == "__main__":
    main()
