FROM ubuntu:24.04 AS toolchain
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential cmake ninja-build ca-certificates python3 \
 && rm -rf /var/lib/apt/lists/*

FROM toolchain AS build
WORKDIR /src
COPY . .
RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
 && cmake --build build

FROM build AS test
RUN ctest --test-dir build --output-on-failure

# Another project, tests/consumer, which fetches smollerGraph and links the
# library, built on these sources, which FetchContent takes in place of the
# download, so a change that breaks it for other projects fails here. It
# doesn't ask for sg, so cpp-httplib isn't downloaded, which the last command
# checks.
FROM toolchain AS consumer
WORKDIR /src
COPY . .
RUN cmake -S tests/consumer -B /consumer -G Ninja \
      -DFETCHCONTENT_SOURCE_DIR_SMOLLERGRAPH=/src \
 && cmake --build /consumer \
 && ctest --test-dir /consumer --output-on-failure \
 && test ! -e /consumer/_deps/httplib-src

# GDB, beside smollerGraph built for a debugger by the debug preset, in
# build-debug, with the animals loaded into animals.sg. GDB runs on Linux, and
# not on a Mac with Apple silicon, so this is where it runs on any machine:
# docker build --target debug -t smollergraph-debug . makes the image, and
# docker run --rm -it --cap-add=SYS_PTRACE smollergraph-debug opens a shell in
# it. GDB can attach to a program that's already running there, which a Linux
# kernel that restricts it, as Ubuntu's does, allows with SYS_PTRACE.
FROM toolchain AS debug
# libc6-dbg has the C library's debug information, so GDB names the calls
# in it, such as where a thread waits for work, and ps and pidof find a
# program to attach to.
RUN apt-get update \
 && apt-get install -y --no-install-recommends gdb libc6-dbg procps curl \
 && rm -rf /var/lib/apt/lists/*
# GDB turns off address space randomization for the programs it runs, so
# their addresses are the same each time, and Docker doesn't let a program
# turn it off, so GDB would warn on each run. Here it doesn't try. GDB reads
# a folder's .gdbinit only from a folder it's told it may, and ours, in /src,
# loads the printers for our types.
RUN mkdir -p /root/.config/gdb \
 && printf '%s\n' 'set disable-randomization off' \
      'add-auto-load-safe-path /src/.gdbinit' > /root/.config/gdb/gdbinit
WORKDIR /src
COPY . .
# The printers' tests run here, as GDB is here.
RUN cmake --preset debug \
 && cmake --build --preset debug \
 && ctest --preset debug -R '^gdb\.' \
 && ./build-debug/sg load animals.sg examples/data/animals.txt

FROM python:3.13-slim AS lint
RUN pip install --no-cache-dir clang-format==19.1.7 cpplint==2.0.2
WORKDIR /lint
COPY CPPLINT.cfg .clang-format ./
COPY include include
COPY src src
COPY tests tests
COPY tools tools
COPY ui ui
COPY examples examples
RUN find include src tests tools ui examples \
      -name '*.cc' -o -name '*.h' -o -name '*.js' -o -name '*.java' \
 | xargs clang-format --dry-run --Werror \
 && cpplint --recursive --quiet include src tests tools examples

# Clang 18, with clang-tidy, and what measures the code the tests run: Clang's
# runtime, which writes the counts, and LLVM's tools, which read them.
FROM toolchain AS clang
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      clang-18 clang-tidy-18 libclang-rt-18-dev llvm-18 \
 && rm -rf /var/lib/apt/lists/*
ENV PATH=/usr/lib/llvm-18/bin:$PATH CXX=clang++

FROM clang AS tidy
WORKDIR /src
COPY . .
RUN cmake -S . -B build -G Ninja \
 && run-clang-tidy -quiet -p build '^/src/(src|tools)/'

# Which of our lines and branches the tests run, as pages in the API docs'
# look: docker build --target coverage --output coverage . writes them to
# coverage/, with llvm-cov's table in report.txt.
FROM clang AS coverage-build
WORKDIR /src
COPY . .
RUN tools/coverage.sh /coverage \
 && python3 tools/coverage_report.py /coverage

FROM scratch AS coverage
COPY --from=coverage-build /coverage /

# The docs as CI publishes them: docker build --target docs --output site . writes them to site/.
# MkDocs makes the pages from docs/ with Material for its theme, and docs/theme/api.py the API reference
# among them, from the comments in include/'s headers, through Doxygen's XML.
FROM python:3.13-slim AS docs-site
ENV NO_MKDOCS_2_WARNING=1
RUN apt-get update \
 && apt-get install -y --no-install-recommends doxygen \
 && rm -rf /var/lib/apt/lists/*
RUN pip install --no-cache-dir mkdocs==1.6.1 mkdocs-material==9.8.2
WORKDIR /src
COPY mkdocs.yml ./
COPY docs docs
COPY include include
RUN mkdocs build --strict --site-dir /site

# The explorer as it runs in a browser: the library built as WebAssembly by
# Emscripten, in its own image, beside the page's files, with the module's
# test run in Node.
FROM emscripten/emsdk:7.0.0 AS explorer
RUN apt-get update \
 && apt-get install -y --no-install-recommends ninja-build \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN emcmake cmake -S . -B build-web -G Ninja \
 && cmake --build build-web \
 && ctest --test-dir build-web --output-on-failure

# The downloads a release has from here, sg for Linux, on the processor the
# image is built on, and the explorer for any web server:
# docker build --target linux-package --output dist . writes the first to
# dist/, and --target web-package the second. Each packs what passed its
# tests.
#
# sg for Linux is built on the oldest system it's for, Ubuntu 22.04, as a
# program built against a newer C library asks for its newer functions: built
# on 24.04, sg wouldn't start on 22.04 or Debian 12. 22.04's own CMake is
# older than ours, so it comes from Python's package index.
FROM ubuntu:22.04 AS linux-package-build
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      g++-12 ninja-build python3-pip ca-certificates \
 && rm -rf /var/lib/apt/lists/* \
 && pip install --no-cache-dir cmake==3.31.6
ENV CC=gcc-12 CXX=g++-12
WORKDIR /src
COPY . .
RUN cmake -S . -B build -G Ninja \
 && cmake --build build \
 && ctest --test-dir build --output-on-failure \
 && cpack --config build/CPackConfig.cmake -B /packages

FROM scratch AS linux-package
COPY --from=linux-package-build /packages/*.tar.gz /

FROM explorer AS web-package-build
RUN cpack --config build-web/CPackConfig.cmake -B /packages

FROM scratch AS web-package
COPY --from=web-package-build /packages/*.zip /

# The container image that .github/workflows/image.yml publishes as
# ghcr.io/smollergraph/smollergraph. sg, ui/ and data/ come from the Linux
# archive above, and the Wikidata graph is loaded and embedded in the build,
# which keeps the container's start down to sg serve:
#   docker build --target image -t smollergraph .
#   docker run --rm -p 8474:8474 smollergraph
FROM linux-package-build AS image-files
RUN mkdir /opt/smollergraph \
 && tar -xzf /packages/*.tar.gz -C /opt/smollergraph --strip-components=1

FROM ubuntu:24.04 AS image
# sg has no SIGTERM handler, and Linux drops unhandled signals to PID 1.
RUN apt-get update \
 && apt-get install -y --no-install-recommends tini \
 && rm -rf /var/lib/apt/lists/* \
 && install -d -o ubuntu -g ubuntu /graphs
COPY --from=image-files /opt/smollergraph /opt/smollergraph
# Ahead of /usr/bin, where Ubuntu has another sg, which changes groups.
ENV PATH=/opt/smollergraph:$PATH
# uid 1000, the usual first user on a Linux host, for mounted folders.
USER ubuntu
WORKDIR /graphs
RUN sg load wikidata.sg /opt/smollergraph/data/wikidata.txt \
 && sg embed wikidata.sg PARENT_TAXON
EXPOSE 8474
ENTRYPOINT ["tini", "--", "sg"]
CMD ["serve", "wikidata.sg", "8474", "0.0.0.0"]

# The docs, the explorer at explorer/, and the coverage report at coverage/,
# as https://smollergraph.github.io has them.
FROM scratch AS docs
COPY --from=docs-site /site /
COPY --from=explorer /src/build-web/explorer /explorer
COPY --from=coverage-build /coverage /coverage
