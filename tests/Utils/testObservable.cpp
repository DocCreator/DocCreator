/*
  Patterns::Observable::notifyAll(), when an observer changes the list.

  B: the list was iterated while an observer's update() could change it:
  an observer removing itself made the next one be skipped, and one
  removed by another was still called.
*/

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <vector>

#include "patterns/observable.h"
#include "patterns/observer.h"

namespace {

  class Recorder : public Patterns::Observer
  {
  public:
    Recorder(int id, std::vector<int> &calls)
      : _id(id)
      , _calls(calls)
    {}
    void update() override
    {
      _calls.push_back(_id);
      if (onUpdate)
        onUpdate();
    }
    std::function<void()> onUpdate;

  private:
    int _id;
    std::vector<int> &_calls;
  };

} //namespace

TEST_CASE("An observer that removes itself does not make the next one skipped")
{
  std::vector<int> calls;
  Patterns::Observable observable;
  Recorder a(1, calls), b(2, calls), c(3, calls);
  observable.addObserver(&a);
  observable.addObserver(&b);
  observable.addObserver(&c);
  a.onUpdate = [&] { observable.removeObserver(&a); };

  observable.notifyAll();
  REQUIRE(calls == std::vector<int>{ 1, 2, 3 });

  calls.clear();
  observable.notifyAll();
  REQUIRE(calls == std::vector<int>{ 2, 3 });
}

TEST_CASE("An observer removed by another is not called")
{
  std::vector<int> calls;
  Patterns::Observable observable;
  Recorder a(1, calls), b(2, calls), c(3, calls);
  observable.addObserver(&a);
  observable.addObserver(&b);
  observable.addObserver(&c);
  a.onUpdate = [&] { observable.removeObserver(&b); };

  observable.notifyAll();
  REQUIRE(calls == std::vector<int>{ 1, 3 });
}

TEST_CASE("An observer added during a notification is notified from the next one")
{
  std::vector<int> calls;
  Patterns::Observable observable;
  Recorder a(1, calls), b(2, calls);
  observable.addObserver(&a);
  a.onUpdate = [&] { observable.addObserver(&b); };

  observable.notifyAll();
  REQUIRE(calls == std::vector<int>{ 1 });

  calls.clear();
  a.onUpdate = nullptr;
  observable.notifyAll();
  REQUIRE(calls == std::vector<int>{ 1, 2 });
}
