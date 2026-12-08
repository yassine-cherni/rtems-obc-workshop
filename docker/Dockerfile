# syntax=docker/dockerfile:1

# RTEMS 7 ARM toolchain and arm/stm32f4 BSP on Void Linux.
# No lab or application code is inside: the workshop repository is bind
# mounted at /work.
#
# RSB_REF, RTEMS_REF and RTEMS_WAF_REF accept a branch, a tag or a full commit
# SHA and default to main. The commits actually used are written to
# /opt/rtems/app-support/BUILDINFO. To freeze a build, pass SHAs with
# --build-arg.

FROM ghcr.io/void-linux/void-glibc-full:latest

ARG RSB_REF=main
ARG RTEMS_REF=main
ARG RTEMS_WAF_REF=main

LABEL org.opencontainers.image.title="rtems-obc-tools" \
      org.opencontainers.image.description="RTEMS 7 ARM toolchain and arm/stm32f4 BSP on Void Linux" \
      org.opencontainers.image.source="https://github.com/yassine-cherni/rtems-obc-workshop"

# libexpat, python3-devel, readline, ncurses: GDB build.
# util-linux provides rev and texinfo provides install-info, both used by RSB.
# openocd, stlink, picocom: optional flash and console tools.
RUN xbps-install -Syu xbps \
    && xbps-install -Syu \
    && xbps-install -y \
        base-devel bash git make ninja pkg-config \
        vim \
        python3 python3-devel \
        unzip bison flex texinfo zlib-devel \
        curl xz bzip2 patch ca-certificates diffutils which file \
        expat-devel ncurses-devel readline-devel util-linux \
        openocd stlink picocom \
    && (command -v python >/dev/null || ln -s python3 /usr/local/bin/python) \
    && command -v rev && command -v install-info && command -v python \
    && rm -rf /var/cache/xbps/*

COPY --chmod=755 rtems-build /usr/local/bin/rtems-build

# The RSB must not run as root. HOME is /tmp so the image also works with
# "docker run --user <host uid>", where no home directory exists.
RUN groupadd --gid 10001 rtems \
    && useradd --uid 10001 --gid rtems --create-home --shell /bin/bash rtems \
    && mkdir -p /opt/rtems /work \
    && chown rtems:rtems /opt/rtems

USER rtems
WORKDIR /opt/rtems
ENV HOME=/tmp \
    RTEMS_PREFIX=/opt/rtems/7 \
    RTEMS_SUPPORT=/opt/rtems/app-support \
    RTEMS_BSP=arm/stm32f4

# Layer 1: cross toolchain (arm-rtems7). Slow. It is its own layer so a failure
# in the BSP layer does not redo it locally.
RUN set -eux; \
    git_at() { git init -q "$3"; git -C "$3" fetch -q ${4:+--depth "$4"} "$1" "$2"; git -C "$3" checkout -q --detach FETCH_HEAD; }; \
    git_at https://gitlab.rtems.org/rtems/tools/rtems-source-builder.git "$RSB_REF" /tmp/rsb; \
    mkdir -p "$RTEMS_SUPPORT"; \
    echo "rsb $(git -C /tmp/rsb rev-parse HEAD)" > "$RTEMS_SUPPORT/BUILDINFO"; \
    cd /tmp/rsb/rtems; \
    for i in 1 2 3 4 5; do \
        ../source-builder/sb-set-builder --source-only-download 7/rtems-arm && break; \
        [ "$i" = 5 ] && exit 1; sleep 15; \
    done; \
    ../source-builder/sb-set-builder --log=/tmp/rsb.log --prefix="$RTEMS_PREFIX" 7/rtems-arm \
        || { tail -n 80 /tmp/rsb.log; exit 1; }; \
    test -x "$RTEMS_PREFIX/bin/arm-rtems7-gcc"; \
    test -x "$RTEMS_PREFIX/bin/arm-rtems7-gdb"; \
    cd /; rm -rf /tmp/rsb

# Set only after the toolchain exists so the RSB never sees half-installed tools.
ENV PATH=${RTEMS_PREFIX}/bin:${PATH}

# Layer 2: RTEMS kernel and the arm/stm32f4 BSP, plus waf and rtems_waf for labs.
# USART2 (PA2 TX, PA3 RX, 115200 baud) is enabled because every USART is off by
# default in this BSP, and the workshop console is wired to USART2.
RUN set -eux; \
    git_at() { git init -q "$3"; git -C "$3" fetch -q ${4:+--depth "$4"} "$1" "$2"; git -C "$3" checkout -q --detach FETCH_HEAD; }; \
    git_at https://gitlab.rtems.org/rtems/rtos/rtems.git "$RTEMS_REF" /tmp/rtems; \
    cd /tmp/rtems; \
    printf '[%s]\nSTM32F4_ENABLE_USART_2 = True\nSTM32F4_ENABLE_USART_3 = False\n' "$RTEMS_BSP" > config.ini; \
    ./waf configure --prefix="$RTEMS_PREFIX"; \
    ./waf; \
    ./waf install; \
    cp waf "$RTEMS_SUPPORT/waf"; \
    git_at https://gitlab.rtems.org/rtems/tools/rtems_waf.git "$RTEMS_WAF_REF" "$RTEMS_SUPPORT/rtems_waf" 1; \
    { echo "rtems $(git rev-parse HEAD)"; echo "rtems_waf $(git -C "$RTEMS_SUPPORT/rtems_waf" rev-parse HEAD)"; } >> "$RTEMS_SUPPORT/BUILDINFO"; \
    rm -rf "$RTEMS_SUPPORT/rtems_waf/.git"; \
    test -d "$RTEMS_PREFIX/arm-rtems7/stm32f4"; \
    grep -rq '^#define STM32F4_ENABLE_USART_2' --include=bspopts.h "$RTEMS_PREFIX/arm-rtems7/stm32f4"; \
    cd /; rm -rf /tmp/rtems

# Interactive utilities are installed after the expensive RTEMS build layers.
# Changes here do not invalidate the toolchain or BSP build layers.
USER root
RUN xbps-install -Sy tree ncurses \
    && rm -rf /var/cache/xbps/*
COPY --chmod=644 bashrc /tmp/.bashrc
USER rtems

WORKDIR /work
CMD ["bash"]
