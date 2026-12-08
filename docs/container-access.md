# Container access and hardware permissions

## Default development shell

Start the environment from the repository root:

```sh
./run.sh
```

The interactive shell runs with the invoking host user's numeric UID and GID. The prompt shows the host username, container hostname, and current directory, for example:

```text
ros2@ws:/work$
```

A bare `cd` returns to `/work`, the mounted workshop repository. `tree` and `clear` are included in the image.

## Optional root shell

The default shell is not root. For administrative tasks such as installing an additional Void package, open a root shell explicitly:

```sh
docker exec -u 0:0 -it -w /work "${RTEMS_CONTAINER:-rtems-obc-workshop}" bash -i
```

Inside that shell, use XBPS directly (there is no need to use `sudo` as root):

```sh
xbps-install -Sy package-name
```

Exit with `exit` to return to the host. The root shell has the same container device access configured for the workshop.

## USB and serial device access

The launcher deliberately retains `--privileged` and bind-mounts the host `/dev` into the container. It also forwards the invoking host user's supplementary numeric groups with Docker `--group-add`.

For serial devices whose host device nodes are group-owned by `dialout`, the host account must belong to `dialout`. Check the actual permissions on the host:

```sh
ls -l /dev/ttyACM*
id -nG
getent group dialout
```

If the device nodes are owned by `dialout` and the host user is not a member, a host administrator can add that account:

```sh
usermod -aG dialout USERNAME
```

Log out and back in so the new group membership is active. Then recreate the persistent container so Docker receives the updated supplementary groups:

```sh
./run.sh --recreate
```

If the device nodes are owned by a different group, grant the host account membership in that actual device group instead. Do not make USB device nodes world-writable merely to avoid configuring group access.

`--privileged` gives this workshop container broad access to host devices and capabilities. It is intentionally retained for this local hardware workshop; use the container only with trusted workshop code and participants.
