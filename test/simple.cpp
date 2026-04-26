// test/simple.cpp
// Compile to IR:
//   clang++ -O0 -emit-llvm -S -fno-discard-value-names simple.cpp -o simple.ll
// Run pass:
//   opt -load-pass-plugin ./build/CHA.so -passes=cha -disable-output simple.ll

class Animal {
public:
  virtual void eat() {}
  virtual void move() {}
};

class Dog : public Animal {
public:
  void eat() override {}
  void move() override {}
};

class Cat : public Animal {
public:
  void eat() override {}
};

void dispatch(Animal *a) {
  a->eat();   // indirect call: CHA candidate
  a->move();  // indirect call: CHA candidate
}

int main() {
  Dog d;
  Cat c;
  dispatch(&d);
  dispatch(&c);
  return 0;
}
