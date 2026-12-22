# Base: import ubuntu-base-26.04.1-base-amd64.tar.gz from cdimage.ubuntu.com with
#   docker import ubuntu-base-26.04.1-base-amd64.tar.gz ubuntu:26.04-base
# or use "FROM ubuntu:26.04" where Docker Hub works (it was rate limited in the cloud session).
FROM ubuntu:26.04-base
ENV DEBIAN_FRONTEND=noninteractive
RUN sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/ubuntu.sources && apt-get update && apt-get install --yes eatmydata
RUN eatmydata apt-get build-dep --yes --no-install-recommends okular
RUN eatmydata apt-get build-dep --yes --no-install-recommends poppler
RUN eatmydata apt-get install --yes --no-install-recommends ninja-build git gdb python3 clang clang-format-19 ccache dbus xauth
# Needed by the GUI tests, not by the build
RUN eatmydata apt-get install --yes --no-install-recommends breeze-icon-theme kf6-breeze-icon-theme shared-mime-info xvfb openbox fonts-dejavu-core poppler-data qt6-svg-plugins qpdf
