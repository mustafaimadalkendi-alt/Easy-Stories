# ROCKNIX Sysroot Extraction Guide

## Step 1 — extract and fix sysroot on the build machine

```bash
echo "# create python script"
cat <<'EOF' > /tmp/sysroot-relativelinks.py
#!/usr/bin/env python3
import sys, os

topdir = os.path.abspath(sys.argv[1])

for subdir, dirs, files in os.walk(topdir):
    for f in files + dirs:
        filep = os.path.join(subdir, f)
        if not os.path.islink(filep):
            continue
        link = os.readlink(filep)
        if not os.path.isabs(link):
            continue
        if link.startswith(topdir):
            stripped = link[len(topdir):]
        elif link.startswith("/mnt/"):
            idx = link.find("/sysroot/")
            if idx == -1:
                continue
            stripped = link[idx + len("/sysroot"):]
        else:
            stripped = link  # plain /usr/... style
        new_target = os.path.relpath(topdir + stripped, subdir)
        print(f"Fixing: {filep}\n  {link} -> {new_target}")
        os.unlink(filep)
        os.symlink(new_target, filep)
EOF

echo "# setting environment variables"
export ROCKNIX_PATH=/mnt/rocknix/distribution
export PROJECT=ROCKNIX
export DEVICE=H700    # or RK3326
export ARCH=aarch64
export ROCKNIX_SYSROOT=$ROCKNIX_PATH/build.$PROJECT-$DEVICE.$ARCH/toolchain/aarch64-rocknix-linux-gnu/sysroot
export TOOLCHAIN_PREFIX=$ROCKNIX_PATH/build.$PROJECT-$DEVICE.$ARCH/toolchain
export TMP_SYSROOT=/tmp/sysroot
export BUILD_DIR=$ROCKNIX_PATH/build.$PROJECT-$DEVICE.$ARCH
export SYSROOT_ARCHIVE=umfeld-rocknix-$DEVICE-sdk_$(date +%Y-%m-%d)--sysroot

echo "# copy sysroot to tmp ( may take a while )"
rm -rf $TMP_SYSROOT
cp -r $ROCKNIX_SYSROOT $TMP_SYSROOT

echo "# fix absolute symlinks"
python3 /tmp/sysroot-relativelinks.py $TMP_SYSROOT

echo "# strip all hardcoded build host paths from all text files"
grep --binary-files=without-match -rl "/mnt/rocknix" $TMP_SYSROOT | \
    xargs sed -i "s|$ROCKNIX_SYSROOT||g; s|$TOOLCHAIN_PREFIX||g; s|$BUILD_DIR/build/[^ '\"]*||g; s|$BUILD_DIR/install_pkg/[^ '\"]*||g; s|$BUILD_DIR||g"

echo "# verify nothing remains (should print nothing)"
grep --binary-files=without-match -rl "/mnt/rocknix" $TMP_SYSROOT \
    && echo "WARNING: paths remain!" || echo "OK: no hardcoded paths found"

echo "# pack it up ( may take a while )"
tar -czf /tmp/$SYSROOT_ARCHIVE.tar.gz -C /tmp sysroot
```

## Step 2 — transfer to host machine and extract

step 2 is run on host machine. it should happen immediately after step 1 ( mind the fragile names derived from `date` )

```bash
echo "# setting environment variables"
export DEVICE=H700    # RK3326
export SYSROOT_ARCHIVE=umfeld-rocknix-$DEVICE-sdk_$(date +%Y-%m-%d)--sysroot 
export SDK_PATH=~/Documents/dev/umfeld/SDKs/umfeld-rocknix-$DEVICE-sdk_$(date +%Y-%m-%d)/
export BUILD_MACHINE_LOCATION=some_one@some_ip_address

echo "# copy sysroot to host ( may take a while )"
cd /tmp
rsync -a --progress $BUILD_MACHINE_LOCATION:/tmp/$SYSROOT_ARCHIVE.tar.gz .
mkdir -p $SDK_PATH
tar -xzf $SYSROOT_ARCHIVE.tar.gz -C $SDK_PATH
```

## Notes

- The sysroot is located at `build.$PROJECT-$DEVICE.$ARCH/toolchain/aarch64-rocknix-linux-gnu/sysroot`, **not** at `image/system` (which is the runtime rootfs and lacks headers).
- Do **not** use `--copy-links` or `--copy-unsafe-links` with rsync when pulling the sysroot — it will loop infinitely on self-referential symlinks (e.g. ncurses). Use plain `-a` and fix symlinks with the script instead.
- Hardcoded paths appear in multiple file types: `.pc` (pkg-config), `.la` (libtool archives), `.cmake`, and shell scripts in `usr/bin`. All must be patched before packing.
- Files in `usr/share/autoconf` contain build-host paths baked into compiled m4 caches — these are source-reference metadata only and do not affect cross-compilation. Leave them alone.
- For CMake, point `CMAKE_SYSROOT` at the extracted sysroot directory.
