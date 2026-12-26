# Homebrew formula template for mathanim (macOS).
#
# After publishing a source release tag on GitHub, fill in the real sha256:
#   curl -L https://github.com/alice-bluearchive/mathanim/archive/refs/tags/v0.1.0.tar.gz -o mathanim.tar.gz
#   shasum -a 256 mathanim.tar.gz
# then copy this file to a tap repo as Formula/mathanim.rb.
class Mathanim < Formula
  desc "Zero-dependency C++ math animation library (Manim-like)"
  homepage "https://github.com/alice-bluearchive/mathanim"
  url "https://github.com/alice-bluearchive/mathanim/archive/refs/tags/v0.1.0.tar.gz"
  sha256 "REPLACE_WITH_RELEASE_TARBALL_SHA256"
  license "MIT"
  head "https://github.com/alice-bluearchive/mathanim.git", branch: "main"

  depends_on "cmake" => :build

  def install
    system "cmake", "-S", ".", "-B", "build",
            "-DCMAKE_BUILD_TYPE=Release",
            "-DCMAKE_INSTALL_PREFIX=#{prefix}",
            "-DMATHANIM_BUILD_EXAMPLES=OFF",
            "-DMATHANIM_BUILD_TESTS=OFF"
    system "cmake", "--build", "build", "-j", ENV.make_jobs
    system "cmake", "--install", "build"
  end

  test do
    # 字体与下游 find_package 都能用
    system "cmake", "-S", ".", "-B", "smoke",
            "-DCMAKE_PREFIX_PATH=#{prefix}"
    assert_predicate prefix/"share/mathanim/fonts/KaTeX_Main-Regular.ttf", :exist?
  end
end
