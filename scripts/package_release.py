Import("env")

import hashlib
import os
import shutil
import subprocess
import sys
import zipfile


def read_version(project_dir):
    header = os.path.join(project_dir, "src", "diagnostics.h")
    with open(header, encoding="utf-8") as source:
        for line in source:
            if line.startswith("#define PEU_FIRMWARE_VERSION"):
                return line.split('"')[1]
    raise RuntimeError("PEU_FIRMWARE_VERSION nao encontrada")


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def package_release(source, target, env):
    project_dir = env.subst("$PROJECT_DIR")
    build_dir = env.subst("$BUILD_DIR")
    variant = env.subst("$PIOENV")
    version = read_version(project_dir)
    output_dir = os.path.join(project_dir, "release", version, variant)
    os.makedirs(output_dir, exist_ok=True)

    framework_dir = env.PioPlatform().get_package_dir(
        "framework-arduinoespressif32"
    )
    esptool_dir = env.PioPlatform().get_package_dir("tool-esptoolpy")

    inputs = {
        "bootloader.bin": os.path.join(build_dir, "bootloader.bin"),
        "partitions.bin": os.path.join(build_dir, "partitions.bin"),
        "boot_app0.bin": os.path.join(
            framework_dir, "tools", "partitions", "boot_app0.bin"
        ),
        f"peu-status-{variant}-ota.bin": os.path.join(build_dir, "firmware.bin"),
    }

    for name, path in inputs.items():
        shutil.copy2(path, os.path.join(output_dir, name))

    ota_name = f"peu-status-{variant}-ota.bin"
    factory_name = f"peu-status-{variant}-factory.bin"
    factory_image = os.path.join(output_dir, factory_name)
    subprocess.check_call(
        [
            sys.executable,
            os.path.join(esptool_dir, "esptool.py"),
            "--chip",
            "esp32s3",
            "merge_bin",
            "-o",
            factory_image,
            "--flash_mode",
            "qio",
            "--flash_size",
            "16MB",
            "0x0",
            inputs["bootloader.bin"],
            "0x8000",
            inputs["partitions.bin"],
            "0xe000",
            inputs["boot_app0.bin"],
            "0x10000",
            inputs[ota_name],
        ]
    )

    packaged_files = list(inputs) + [factory_name]
    checksum_file = os.path.join(output_dir, "SHA256SUMS.txt")
    with open(checksum_file, "w", encoding="ascii", newline="\n") as output:
        for name in packaged_files:
            output.write(f"{sha256(os.path.join(output_dir, name))}  {name}\n")

    zip_path = os.path.join(
        output_dir, f"peu-status-{variant}-{version}.zip"
    )
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as archive:
        for name in packaged_files + ["SHA256SUMS.txt"]:
            archive.write(os.path.join(output_dir, name), name)

    print(f"[Release] Pacote gerado em {output_dir}")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", package_release)
