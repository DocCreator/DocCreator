#include "observable.h"

#include "observer.h"

namespace Patterns {

void
Observable::addObserver(Observer *observer)
{
  if (!observers.contains(observer) && observer != nullptr) {
    observers.append(observer);
  }
}

void
Observable::removeObserver(Observer *observer)
{
  if (observer != nullptr && observers.contains(observer)) {
    observers.removeOne(observer);
  }
}

/*
  B: the list was iterated while an observer's update() could change it,
  removing itself or another: the next observer was skipped, or one
  removed, maybe deleted, was called. The observers of the moment are
  notified, those still registered when their turn comes.
*/
void
Observable::notifyAll()
{
  const QList<Observer *> current = observers;
  for (Observer *observer : current) {
    if (observers.contains(observer)) {
      observer->update();
    }
  }
}
} //namespace Patterns
