# syntax=docker/dockerfile:1
FROM 3dshit-toolchain:local AS build
WORKDIR /workspace
COPY . .
RUN make linux test-core test-adversarial test-fuzz test-cli package-linux

FROM 3dshit-toolchain:local AS test
RUN groupadd --gid 10001 runner \
    && useradd --uid 10001 --gid runner --create-home --shell /usr/sbin/nologin runner
ENV MESA_SHADER_CACHE_DISABLE=true
WORKDIR /workspace
COPY --from=build --chown=runner:runner /workspace /workspace
USER runner:runner
CMD ["./scripts/container-test.sh"]
