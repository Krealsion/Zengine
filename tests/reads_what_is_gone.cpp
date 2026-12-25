// Reads what was deleted, for tests/CMakeLists.txt to see that the memory check catches it.
int main() {
  int* volatile gone = new int(0);
  delete gone;
  return *gone;
}
