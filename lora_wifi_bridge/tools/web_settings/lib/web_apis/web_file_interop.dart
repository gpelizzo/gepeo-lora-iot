import 'dart:async';
import 'dart:js_interop';
import 'dart:js_interop_unsafe';
import 'dart:typed_data';

/// JS Interop for File API - ALL JSxxx types isolated here
class WebFileInterop {
  static Future<Uint8List> pickFile(String? accept) async {
    final completer = Completer<Uint8List>();

    try {
      // Create input element
      final document = globalContext['document'] as JSObject;
      final createElementFunc = document['createElement'] as JSFunction;
      final input = createElementFunc.callAsFunction(document, 'input'.toJS) as JSObject;

      input['type'] = 'file'.toJS;
      if (accept != null) {
        input['accept'] = accept.toJS;
      }

      // Set up change event
      final changeCallback = ((JSAny? event) {
        try {
          final target = (event as JSObject)['target'] as JSObject;
          final files = target['files'] as JSObject;
          final length = (files['length'] as JSNumber).toDartInt;

          if (length > 0) {
            // Get first file
            final file = files['0'] as JSObject;

            // Create FileReader
            final fileReaderCtor = globalContext['FileReader'] as JSFunction;
            final reader = fileReaderCtor.callAsConstructor() as JSObject;

            // Set up load event
            final loadCallback = ((JSAny? loadEvent) {
              try {
                final readerTarget = (loadEvent as JSObject)['target'] as JSObject;
                final result = readerTarget['result'] as JSArrayBuffer;

                // Convert JSArrayBuffer to Dart ByteBuffer, then to Uint8List
                final byteBuffer = result.toDart;
                final dartBytes = byteBuffer.asUint8List();
                completer.complete(dartBytes);
              } catch (e) {
                completer.completeError(Exception('Failed to read file: $e'));
              }
            }).toJS;

            reader['onload'] = loadCallback;

            // Read as ArrayBuffer (raw bytes - no encoding issues!)
            final readAsArrayBufferFunc = reader['readAsArrayBuffer'] as JSFunction;
            readAsArrayBufferFunc.callAsFunction(reader, file);
          } else {
            completer.completeError(Exception('No file selected'));
          }
        } catch (e) {
          completer.completeError(Exception('Failed to process file: $e'));
        }
      }).toJS;

      input['onchange'] = changeCallback;

      // Trigger file picker
      final clickFunc = input['click'] as JSFunction;
      clickFunc.callAsFunction(input);
    } catch (e) {
      completer.completeError(Exception('Failed to initialize file picker: $e'));
    }

    return completer.future;
  }
}
