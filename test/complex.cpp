namespace Space {
  class Base {
  public:
    virtual void uniqueMethod() {}
    virtual void overridenMethod() {}
  };

  class Derived : public Base {
  public:
    void overridenMethod() override {}
  };
}

void tryCall(Space::Base* b) {
  try {
    b->uniqueMethod();
    b->overridenMethod();
  } catch (...) {
  }
}

int main() {
  Space::Base b;
  Space::Derived d;
  tryCall(&b);
  tryCall(&d);
  return 0;
}
