# The testing image will use same distribution as VM (check $ lsb_release -a)
FROM ubuntu:22.04

# The below packages will be present on the testing image
RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -yy --no-install-recommends \
        ca-certificates gcc clang make git tree bc valgrind ripgrep \
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/*

# Commands will be executed as an unprivileged user
# RUN mkdir /project \
#     && useradd -M testman && chown -R testman:testman /project
# USER testman

# The testing image will also contain test cases, test script and utilities
# They are not included here

WORKDIR /project
