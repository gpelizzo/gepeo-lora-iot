import 'lib/web_apis/web_file_api.dart';

void main() async {
  print('Testing WebFileApi...');
  try {
    final content = await WebFileApi.pickFileAsString(accept: '.txt');
    print('SUCCESS! File content: ${content.substring(0, 100)}...');
  } catch (e) {
    print('ERROR: $e');
  }
}
