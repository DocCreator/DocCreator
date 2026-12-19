#ifndef RANDOMELEMENT_HPP
#define RANDOMELEMENT_HPP

#include <QObject>
#include <cstdlib>
#include <time.h>

class RandomElement
  : public QObject //B: is it necessary to inherit from QObject ? Is it necessary to have a virtual method ???
{
  Q_OBJECT
public:
  explicit RandomElement(QObject *parent = nullptr);

  //B: return value in [min; max]
  // (min when @a max is less than @a min)
  virtual int randomInt(int min, int max)
  {
    static int Init = 0;
    int rc;

    if (Init == 0) {
      srand(time(nullptr));
      Init = 1;
    }
    //B: the modulo by max - min + 1 was a division by zero for max ==
    // min - 1 (randomInt(0, list.size() - 1) on an empty list)
    if (max < min) {
      return min;
    }
    rc = (rand() % (max - min + 1) + min);

    return (rc);
  }
};

#endif // RANDOMELEMENT_HPP
