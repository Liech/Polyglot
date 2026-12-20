import os
import shutil
import subprocess
import sys
import sysconfig
import tempfile
import urllib.request


def sync_windows(src, dest, extensions):
    try:
        subprocess.check_call([sys.executable, "-m", "ensurepip", "--upgrade"])
    except subprocess.CalledProcessError:
        print("Warning: Could not bootstrap pip. Ensure your Python environment is valid.")

    if not os.path.exists(dest):
        print(f"Creating directory: {dest}")
        os.makedirs(dest)
        shutil.copytree(src, dest, dirs_exist_ok=True)
        changed = True
    else:
        changed = False

    if changed and extensions:
        print(f"Installing extensions into {dest}...")
        subprocess.check_call([
            sys.executable, "-m", "pip", "install",
            "--target", dest,
            *extensions
        ])
    elif not changed:
        print("Python folder already exists. Skipping sync/install.")


def sync_posix(dest, extensions):
    if os.path.exists(dest):
        print("Python folder already exists. Skipping sync/install.")
        return

    py_ver = f"python{sys.version_info.major}.{sys.version_info.minor}"
    bin_dir = os.path.join(dest, "bin")
    lib_dir = os.path.join(dest, "lib", py_ver)
    site_packages = os.path.join(lib_dir, "site-packages")

    print(f"Creating self-contained Python directory: {dest}")
    try:
        os.makedirs(bin_dir, exist_ok=True)
        os.makedirs(lib_dir, exist_ok=True)

        local_python = os.path.join(bin_dir, "python3")
        shutil.copy2(sys.executable, local_python)

        stdlib = sysconfig.get_path("stdlib")
        platstdlib = sysconfig.get_path("platstdlib")
        if stdlib and os.path.isdir(stdlib):
            shutil.copytree(stdlib, lib_dir, dirs_exist_ok=True, symlinks=True)
        if platstdlib and os.path.isdir(platstdlib) and os.path.abspath(platstdlib) != os.path.abspath(stdlib):
            shutil.copytree(platstdlib, lib_dir, dirs_exist_ok=True, symlinks=True)

        os.makedirs(site_packages, exist_ok=True)

        env = os.environ.copy()
        env["PYTHONHOME"] = dest
        env["PYTHONNOUSERSITE"] = "1"

        has_pip = subprocess.call(
            [local_python, "-m", "pip", "--version"],
            env=env,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        ) == 0

        if not has_pip:
            try:
                subprocess.check_call([local_python, "-m", "ensurepip", "--upgrade"], env=env)
                has_pip = True
            except subprocess.CalledProcessError:
                pass

        if not has_pip:
            print("Bootstrapping pip via get-pip.py...")
            with tempfile.TemporaryDirectory() as tmp_dir:
                get_pip_path = os.path.join(tmp_dir, "get-pip.py")
                urllib.request.urlretrieve("https://bootstrap.pypa.io/get-pip.py", get_pip_path)
                subprocess.check_call([local_python, get_pip_path, "--no-warn-script-location"], env=env)

        if extensions:
            print(f"Installing extensions into {site_packages}...")
            subprocess.check_call([local_python, "-m", "pip", "install", "--no-warn-script-location", *extensions], env=env)
    except Exception:
        shutil.rmtree(dest, ignore_errors=True)
        raise


def sync_and_install(src, dest, extensions):
    extensions = [ext for ext in extensions if ext.strip()]
    if os.name == "nt":
        sync_windows(src, dest, extensions)
    else:
        sync_posix(dest, extensions)


if __name__ == "__main__":
    # sys.argv[1] = src, sys.argv[2] = dest, sys.argv[3:] = extensions
    sync_and_install(sys.argv[1], sys.argv[2], sys.argv[3:])