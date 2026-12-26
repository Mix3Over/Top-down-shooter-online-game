#pragma once

class Bullet {
  public:
    int id;
    int playerId;

    int positionX;
    int positionY;
    int direction;
    int speed;
    int lifetime;
    int damage;
    int team = -1;
};
