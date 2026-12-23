# The bench's system with a kernel to boot, for old-cpu.sh.
FROM w4w-bench:trixie
USER root
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        linux-image-amd64 initramfs-tools e2fsprogs kmod \
    && printf 'virtio_pci\nvirtio_blk\next4\n' >> /etc/initramfs-tools/modules && update-initramfs -u \
    && rm -rf /var/lib/apt/lists/*
