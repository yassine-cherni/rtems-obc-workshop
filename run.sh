
#!/usr/bin/env bash
set -Eeuo pipefail

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"

IMAGE="${RTEMS_IMAGE:-ghcr.io/yassine-cherni/rtems-obc-workshop:latest}"
CONTAINER="${RTEMS_CONTAINER:-rtems-obc-workshop}"

PULL=1
RECREATE=0
MODE=run

usage() {
    cat <<EOF
RTEMS OBC Workshop

Usage:
  ./run.sh                  Pull latest image and enter container
  ./run.sh --no-pull        Use the locally cached image
  ./run.sh --recreate       Backup and recreate the persistent container
  ./run.sh --status         Show container status
  ./run.sh --stop           Stop container without deleting it
  ./run.sh --help           Show this help

Environment:
  RTEMS_IMAGE               Override Docker image
  RTEMS_CONTAINER           Override container name
EOF
}

while (($#)); do
    case "$1" in
        --no-pull)
            PULL=0
            ;;
        --recreate)
            RECREATE=1
            ;;
        --status)
            [[ "$MODE" == run ]] || {
                echo "Error: incompatible modes."
                exit 1
            }
            MODE=status
            ;;
        --stop)
            [[ "$MODE" == run ]] || {
                echo "Error: incompatible modes."
                exit 1
            }
            MODE=stop
            ;;
        --help|-h)
            usage
            exit 0
            ;;
        *)
            echo "Unknown argument: $1"
            usage
            exit 1
            ;;
    esac
    shift
done

command -v docker >/dev/null 2>&1 || {
    echo "Error: Docker is not installed."
    exit 1
}

# Show status or stop without pulling an image.
if [[ "$MODE" == status ]]; then
    docker ps -a --filter "name=^/${CONTAINER}$"
    exit 0
fi

if [[ "$MODE" == stop ]]; then
    if docker container inspect "$CONTAINER" >/dev/null 2>&1; then
        docker stop "$CONTAINER"
    else
        echo "Container does not exist: $CONTAINER"
    fi
    exit 0
fi

# Verify access to the Docker daemon.
if ! docker info >/dev/null 2>&1; then
    echo "Error: cannot access the Docker daemon."
    echo "Check that Docker is running and your user has permission."
    exit 1
fi

# Pull the published image or use the local copy.
if [[ "$PULL" == 1 ]]; then
    echo "Pulling $IMAGE ..."
    docker pull "$IMAGE"
elif ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    echo "Error: image is not available locally: $IMAGE"
    exit 1
fi

# Pass the host user's supplementary groups into the container.
# This helps preserve permissions on USB and serial device nodes.
HOST_GROUP_ARGS=()
HOST_UID="$(id -u)"
HOST_GID="$(id -g)"
HOST_USER="$(id -un)"

for gid in $(id -G); do
    if [[ "$gid" != "$HOST_GID" ]]; then
        HOST_GROUP_ARGS+=(--group-add "$gid")
    fi
done

echo
echo "========================================"
echo "       RTEMS OBC WORKSHOP"
echo "========================================"
echo "Repository: $ROOT_DIR"
echo "Image:      $IMAGE"
echo "Container:  $CONTAINER"
echo "Hardware:   USB /dev passthrough enabled"
echo

# Check whether a persistent container already exists.
if docker container inspect "$CONTAINER" >/dev/null 2>&1; then

    EXISTING_SOURCE="$(
        docker inspect --format \
        '{{range .Mounts}}{{if eq .Destination "/work"}}{{.Source}}{{end}}{{end}}' \
        "$CONTAINER"
    )"

    # Never reuse a container attached to another repository.
    if [[ "$EXISTING_SOURCE" != "$ROOT_DIR" ]]; then
        echo "Error: existing container belongs to another repository."
        echo "Existing: $EXISTING_SOURCE"
        echo "Current:  $ROOT_DIR"
        exit 1
    fi

    if [[ "$RECREATE" == 1 ]]; then

        # Preserve the old writable container filesystem before replacement.
        BACKUP_IMAGE="rtems-obc-workshop:backup-$(date +%Y%m%d-%H%M%S)"

        echo "Backing up existing container to $BACKUP_IMAGE ..."

        docker commit "$CONTAINER" "$BACKUP_IMAGE"

        echo "Removing old container ..."
        docker rm -f "$CONTAINER"

        echo "Backup image retained locally: $BACKUP_IMAGE"

    else

        EXISTING_PRIVILEGED="$(
            docker inspect --format '{{.HostConfig.Privileged}}' "$CONTAINER"
        )"

        EXISTING_DEV_MOUNT="$(
            docker inspect --format \
            '{{range .Mounts}}{{if eq .Destination "/dev"}}{{.Source}}{{end}}{{end}}' \
            "$CONTAINER"
        )"

        EXISTING_HOSTNAME="$(docker inspect --format '{{.Config.Hostname}}' "$CONTAINER")"
        EXISTING_IMAGE="$(docker inspect --format '{{.Image}}' "$CONTAINER")"
        CURRENT_IMAGE="$(docker image inspect --format '{{.Id}}' "$IMAGE")"

        # Recreate if the image or hardware configuration has changed.
        if [[ "$EXISTING_PRIVILEGED" != true ||
              "$EXISTING_DEV_MOUNT" != /dev ||
              "$EXISTING_HOSTNAME" != ws ||
              "$EXISTING_IMAGE" != "$CURRENT_IMAGE" ]]; then

            echo "The existing container needs updating."
            echo
            echo "Run:"
            echo "  ./run.sh --recreate"
            echo
            echo "This will first save a backup of its writable filesystem."
            exit 1
        fi

        RUNNING="$(docker inspect --format '{{.State.Running}}' "$CONTAINER")"

        if [[ "$RUNNING" != true ]]; then
            echo "Starting existing container ..."
            docker start "$CONTAINER"
        else
            echo "Reusing existing container ..."
        fi

    fi
fi

# Create a new persistent container if one does not exist.
if ! docker container inspect "$CONTAINER" >/dev/null 2>&1; then

    echo "Creating persistent development container ..."

    docker run -d \
        --name "$CONTAINER" \
        --hostname ws \
        --restart unless-stopped \
        --init \
        --privileged \
        --user "${HOST_UID}:${HOST_GID}" \
        "${HOST_GROUP_ARGS[@]}" \
        --workdir /work \
        --env HOME=/tmp \
        --env "RTEMS_HOST_USER=${HOST_USER}" \
        --mount "type=bind,source=${ROOT_DIR},target=/work" \
        --mount "type=bind,source=/dev,target=/dev" \
        "$IMAGE" \
        sleep infinity

fi

echo
echo "Entering RTEMS development environment..."
echo "Repository: /work"
echo "USB access: enabled"
echo

exec docker exec -it -w /work "$CONTAINER" bash

