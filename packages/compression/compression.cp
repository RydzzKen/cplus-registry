# compression - external C+ wrapper around the built-in compression_native driver.
#
#   import "compression"
#   let gz = compression.compress("hello hello hello")
#   print(compression.decompress(gz))
#
# Requires an interpreter built with the compression_native driver and zlib.

import "compression_native"
import "fs"

fn compress(data, level = -1) {
  return compression_native.gzip_compress(data, level)
}

fn decompress(data) {
  return compression_native.gzip_decompress(data)
}

fn gzip_compress(data, level = -1) {
  return compression_native.gzip_compress(data, level)
}

fn gzip_decompress(data) {
  return compression_native.gzip_decompress(data)
}

fn zlib_compress(data, level = -1) {
  return compression_native.zlib_compress(data, level)
}

fn zlib_decompress(data) {
  return compression_native.zlib_decompress(data)
}

fn deflate_compress(data, level = -1) {
  return compression_native.deflate_compress(data, level)
}

fn deflate_decompress(data) {
  return compression_native.deflate_decompress(data)
}

fn crc32(data) {
  return compression_native.crc32(data)
}

fn adler32(data) {
  return compression_native.adler32(data)
}

fn last_error() {
  return compression_native.last_error()
}

# compress_file(path[, out_path[, level]]) -> path hasil
fn compress_file(path, out_path = nil, level = -1) {
  let target = out_path
  if target == nil {
    target = path + ".gz"
  }
  let data = fs.read(path)
  let packed = compress(data, level)
  if packed == nil {
    return nil
  }
  fs.write(target, packed)
  return target
}

# decompress_file(path, out_path) -> path hasil
fn decompress_file(path, out_path) {
  let data = fs.read(path)
  let unpacked = decompress(data)
  if unpacked == nil {
    return nil
  }
  fs.write(out_path, unpacked)
  return out_path
}
