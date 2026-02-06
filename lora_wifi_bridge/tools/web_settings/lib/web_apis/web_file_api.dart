import 'dart:typed_data';
import 'web_file_interop.dart';

/// Pure Dart interface for browser File API
/// NO JS types exposed - only Dart types (String, Uint8List, Future)
class WebFileApi {
  /// Pick a text file and return its content as bytes
  /// This avoids ANY encoding issues by returning raw bytes
  /// The caller can decide how to interpret the bytes
  static Future<Uint8List> pickFileAsBytes({String? accept}) async {
    return WebFileInterop.pickFile(accept);
  }

  /// Pick a text file and return its content as String
  /// Uses Latin-1 encoding which is 1:1 byte mapping (no UTF-8 issues)
  static Future<String> pickFileAsString({String? accept}) async {
    final bytes = await pickFileAsBytes(accept: accept);
    // Latin-1 encoding: each byte maps directly to a character code
    return String.fromCharCodes(bytes);
  }
}
