#ifndef _MONSTER_H_
#define _MONSTER_H_

#include "tiledata.h"
#include "glyph.h"
#include "geometry.h"
#include <vector>
#include <string>
#include <cstdarg>  // For variadic constructor

class Map;
class Player;

enum Monster_id
{
  M_null = 0,
  M_worm,
  M_cockroach,
  M_termite,
  M_goblin,    // Asciiverse: goblins that dig for the same ore you do
  M_max
};

std::string monster_name(Monster_id id);  // Asciiverse

struct Monster_type
{
  int hp;
  int dig;
  int dig_delay;
  int damage;
  int awareness;
  bool tools;
  bool climb;
  bool cling;
  bool fly;
  glyph sym;
  std::vector<Tile_id> targets;

  Monster_type()
  {
    hp = 1;
    dig = 1;
    dig_delay = 1;
    damage = 1;
  }

  Monster_type(int H, int D, int DD, int DAM, int A,
               bool T, bool C, bool G, bool F,
               char S, nc_color FG, ...) :
    hp (H), dig (D), dig_delay (DD), damage (DAM), awareness (A),
    tools (T), climb (C), cling (G), fly (F)
  {
    sym = glyph(S, FG, c_black);
    va_list ap;
    va_start(ap, FG);
    Tile_id tmp;
    while ((tmp = (Tile_id)(va_arg(ap, int)))) {
      targets.push_back(tmp);
    }
    va_end(ap);
  }

};

struct Monster
{
  Monster();

  Monster_id id;
  Monster_type* type;
  int hp;
  bool dead;
  int rest;
  int posx;
  int posy;

  std::vector<Point> path;

  void follow_path(Map* map, Player *pl);
  void move(Map* map, Player *pl, int movex, int movey);
// Returns true if we fell
  bool fall_if_needed(Map* map, Player *pl);
  void path_to_target(Map* map);
  void take_damage(int dam);

// Asciiverse: worms dig their own tunnel systems, as Whales described
// them: galleries running out from a nest, shafts, branches taken up
// again later and chambers, within a stretch of ground they call home,
// until their digging is done; then they keep to their tunnels.
  int nest_x, nest_y;           // where the system started; -1 before
  int budget;                   // tiles still to dig
  int fails;                    // plans in a row that went nowhere
  int stuck;                    // turns a walk has gone nowhere
  std::vector<Point> plan;      // cells to dig or walk to, in order
  std::vector<Point> branches;  // places to start a side gallery from
  void tunnel(Map* map, Player *pl);

  void set_type(Monster_id mid, Monster_type* mtype = NULL);
private:
  void path_to_random_target(Map* map);
  void plan_tunnel(Map* map);
  int plan_gallery(Map* map, int sx, int sy);
  bool worm_can_enter(Map* map, int x, int y);
  void wander_home(Map* map, Player *pl);
};

#endif
