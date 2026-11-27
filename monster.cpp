#include "monster.h"
#include "map.h"
#include "geometry.h"
#include "globals.h"
#include "rng.h"
#include "window.h"
#include "player.h"
#include <vector>
#include <cstdlib>
#include <algorithm>

Monster::Monster()
{
  hp = 1;
  rest = 0;
  posx = 0;
  posy = 0;
  type = NULL;
  id = M_null;
  dead = false;
  nest_x = -1;
  nest_y = -1;
  budget = 0;
  fails = 0;
  stuck = 0;
}

void Monster::set_type(Monster_id mid, Monster_type* mtype)
{
  id = mid;
  if (mtype) {
    type = mtype;
  } else {
    type = &(MONSTERS[id]);
  }
  hp = type->hp;
}

void Monster::follow_path(Map* map, Player *pl)
{
  if (path.empty()) {
    //debugmsg("No path");
    return;
  }

// Make sure the next step in the path is adjacent to us.
  if (rl_dist(posx, posy, path[0].x, path[0].y) > 1) {
    //debugmsg("Bad path");
    std::vector<Point> tmp = map->path(id, posx, posy, path[0].x, path[0].y);
    for (int i = tmp.size() - 1; i >= 0; i--) {
      path.insert( path.begin(), tmp[i] );
    }
  }

// Make sure the next step in the path is adjacent to us... again.
  if (rl_dist(posx, posy, path[0].x, path[0].y) > 1) {
    //debugmsg("Monster really couldn't path!");
    path.clear();
    return;
  }

  move(map, pl, path[0].x, path[0].y);
  if (posx == path[0].x && posy == path[0].y) {
    path.erase( path.begin() );
  }

}

void Monster::move(Map* map, Player *pl, int movex, int movey)
{
  if (posx == movex && posy == movey) {
    debugmsg("Monster paused");
    return;
  }
  if (!map) {
    debugmsg("Monster::move(NULL,...");
    return;
  }

  if (pl && pl->posx == movex && pl->posy == movey) {
    map->add_msg("The " + monster_name(id) + " bites you!");
    pl->take_damage( type->damage, "a " + monster_name(id) );
    return;
  }

  Tile_id     tile_here = map->get_tile_id(posx, posy);
  Tile_datum* data      = map->get_tile_data(movex, movey);
  Tile_datum* data_here = map->get_tile_data(posx, posy);
// If we "eat" what's here, then eat it and end our turn
  if (!type) {
    type = &(MONSTERS[id]);
  }
  bool ate_tile = false;
  for (int i = 0; !ate_tile && i < type->targets.size(); i++) {
    if (type->targets[i] == tile_here) {
      map->set_tile(posx, posy, T_empty);
      ate_tile = true;
    }
  }
  if (ate_tile) {
    return;
  }

// Can't move there; maybe dig?
  if (data->blocks) {
    if (data->dig > 0) {
      Tile* tile = map->get_tile(movex, movey);
      int dig_power = type->dig;
      if (tile->dig( dig_power )) {
        int bouldery = movey - 1;
        while (map->get_tile_id(movex, bouldery) == T_boulder) {
          map->add_falling(movex, bouldery);
          bouldery--;
        }
      }
      //debugmsg("Monster dig");
      fall_if_needed(map, pl);
      rest = type->dig_delay - 1; // Some monsters take several turns to dig
      return;
    }
    return;
  }
  if (movey < posy) { // Moving upwards!
    if (type->climb || type->fly || type->cling || data_here->climb_cost > 0) {
      posx = movex;
      posy = movey;
      //debugmsg("Monster moved");
    } else if (type->tools) {
      map->add_ladder(posx, posy);
      //debugmsg("Monster put ladder");
    }
  } else {
    posx = movex;
    posy = movey;
    //debugmsg("Monster moved");
  }
  fall_if_needed(map, pl);
}

bool Monster::fall_if_needed(Map* map, Player *pl)
{
  if (type->fly) {
    return false; // If we fly, we never fall!
  }
  if (type->climb && map->get_tile_data(posx, posy)->climb_cost > 0) {
    return false; // We're clinging to a ladder!
  } else if (type->cling && (map->get_tile_data(posx - 1, posy)->blocks ||
                             map->get_tile_data(posx + 1, posy)->blocks   )) {
    return false; // We're climbing a ladder!
  }
  if (map->monster_at(posx, posy + 1)) {
    return false;
  }
  if (pl && pl->posx == posx && pl->posy == posy + 1) {
    return false;
  }
  Tile_datum* below = map->get_tile_data(posx, posy + 1);
  if (below->blocks || below->climb_cost > 0) {
    return false;
  }
// TODO: Falling damage
  move(map, pl, posx, posy + 1);
  fall_if_needed(map, pl);
  return true;
}

void Monster::path_to_target(Map* map)
{
  if (!map) {
    return;
  }
  if (type->targets.empty()) {  // We don't like to gather anything!
    path_to_random_target(map);
    return;
  }
  std::vector<Point> targets;
  for (int x = posx - type->awareness; x <= posx + type->awareness; x++) {
    for (int y = posy - type->awareness; y <= posy + type->awareness; y++) {
      bool found = false;
      Tile_id tile = map->get_tile_id(x, y);
      for (int i = 0; !found && i < type->targets.size(); i++) {
        if (tile == type->targets[i]) {
          targets.push_back( Point(x, y) );
          found = true;
        }
      }
    }
  }
  if (targets.empty()) {  // Couldn't find anything to path to!
    path_to_random_target(map);
    return;
  }
  Point tar = targets[ rng(0, targets.size() - 1) ];
  path = map->path(id, posx, posy, tar.x, tar.y);
}

void Monster::take_damage(int dam)
{
  hp -= dam;
  if (hp <= 0) {
    dead = true;
  }
}

void Monster::path_to_random_target(Map* map)
{
  if (!map) {
    return;
  }
  int minx = posx - 5;
  if (minx < 0) {
    minx = 0;
  }
  int maxx = posx + 5;
  if (maxx > 119) {
    maxx = 119;
  }
  int miny = posy - 5;
  if (miny < 13) {
    miny = 13;
  }
  int maxy = posy + 5;
  if (maxy > 119) {
    maxy = 119;
  }
  path = map->path(id, posx, posy, rng(minx, maxx), rng(miny, maxy));
}

// Asciiverse: names for the messages
std::string monster_name(Monster_id id)
{
  switch (id) {
    case M_worm:      return "worm";
    case M_cockroach: return "cockroach";
    case M_termite:   return "termite";
    case M_goblin:    return "goblin";
    default:          return "thing";
  }
}

// Asciiverse: the worms' tunnel systems.

// How far from its nest a worm's system reaches, across and down
static const int WORM_REACH_X = 14;
static const int WORM_REACH_Y = 9;

bool Monster::worm_can_enter(Map* map, int x, int y)
{
  if (y < 16) {
    return false;  // a crust under the grass is left alone
  }
  if (x < nest_x - WORM_REACH_X || x > nest_x + WORM_REACH_X ||
      y < nest_y - WORM_REACH_Y || y > nest_y + WORM_REACH_Y) {
    return false;
  }
  Tile_id id = map->get_tile_id(x, y);
  // Worms eat their way through soft dirt; stone, ore, boulders and
  // anything a miner built turn them aside.
  if (id != T_dirt && id != T_empty) {
    return false;
  }
  // and they keep out of places they would drop from, into open caves
  return map->get_tile_data(x, y + 1)->blocks ||
         map->get_tile_data(x - 1, y)->blocks ||
         map->get_tile_data(x + 1, y)->blocks;
}

// One gallery from (sx, sy), added to the plan; returns the fresh dirt in it
int Monster::plan_gallery(Map* map, int sx, int sy)
{
// Galleries mostly run across; shafts lead down, sometimes up. The worm
// winds around whatever it cannot eat (ore, boulders, stone) rather than
// stopping at it, so its galleries meander.
  int dx = 0, dy = 0, len;
  int r = rng(1, 100);
  if (r <= 60) {
    dx = (one_in(2) ? 1 : -1);
    len = rng(5, 12);
  } else if (r <= 85) {
    dy = 1;
    len = rng(3, 6);
  } else {
    dy = -1;
    len = rng(2, 4);
  }
  int x = sx, y = sy, dug = 0;
  std::vector<Point> walked;
  walked.push_back(Point(sx, sy));
  for (int steps = 0; dug < len && steps < len * 3; steps++) {
    // Ahead most of the time, a turn now and then, never back; fresh
    // dirt is taken before ground already dug
    int opts[3][2] = { {dx, dy}, {dy, dx}, {-dy, -dx} };
    if (one_in(2)) {
      std::swap(opts[1][0], opts[2][0]);
      std::swap(opts[1][1], opts[2][1]);
    }
    if (one_in(6)) {
      std::swap(opts[0][0], opts[1][0]);
      std::swap(opts[0][1], opts[1][1]);
    }
    int pick = -1;
    for (int pass = 0; pass < 2 && pick < 0; pass++) {
      for (int k = 0; k < 3 && pick < 0; k++) {
        int nx = x + opts[k][0], ny = y + opts[k][1];
        bool been = false;
        for (int w = 0; w < walked.size() && !been; w++) {
          been = (walked[w].x == nx && walked[w].y == ny);
        }
        if (been || !worm_can_enter(map, nx, ny)) {
          continue;
        }
        Tile_id id = map->get_tile_id(nx, ny);
        if (pass == 0 && id != T_dirt) {
          continue;
        }
        // Up through open ground only with a wall to cling to
        if (ny < y && id == T_empty &&
            !map->get_tile_data(nx - 1, ny)->blocks &&
            !map->get_tile_data(nx + 1, ny)->blocks) {
          continue;
        }
        pick = k;
      }
    }
    if (pick < 0) {
      break;
    }
    x += opts[pick][0];
    y += opts[pick][1];
    if (map->get_tile_id(x, y) == T_dirt) {
      dug++;
    }
    if (pick != 0 && one_in(2)) {  // the gallery bends and goes on
      dx = opts[pick][0];
      dy = opts[pick][1];
    }
    walked.push_back(Point(x, y));
    plan.push_back(Point(x, y));
  }
  if (dug == 0) {
    return 0;
  }
// At the end of some galleries, a chamber
  if (dx != 0 && one_in(4)) {
    int cells[5][2] = { {dx, 0}, {dx, -1}, {0, -1}, {-dx, -1}, {-dx, 0} };
    Point end(x, y);
    // The far side first, so every cell lies next to the one before
    for (int i = 0; i < 5; i++) {
      int cx = end.x + cells[i][0], cy = end.y + cells[i][1];
      if (worm_can_enter(map, cx, cy)) {
        plan.push_back(Point(cx, cy));
      }
    }
  }
  return dug;
}

void Monster::plan_tunnel(Map* map)
{
  plan.clear();
  if (budget <= 0) {
    return;
  }
// From where it is, or now and then (and whenever it is in a dead end)
// from an earlier gallery, to branch off it
  for (int attempt = 0; attempt < 4; attempt++) {
    int sx = posx, sy = posy;
    int b = -1;
    if (!branches.empty() && (attempt > 0 || one_in(3))) {
      b = rng(0, branches.size() - 1);
      sx = branches[b].x;
      sy = branches[b].y;
    } else if (attempt > 0) {
      break;
    }
    plan.clear();
    if (sx != posx || sy != posy) {
      plan.push_back(Point(sx, sy));
    }
    int dug = plan_gallery(map, sx, sy);
    if (dug > 0) {
      fails = 0;
      // Places to branch from later: somewhere along it, and its end
      if (branches.size() < 12) {
        branches.push_back(plan[rng(0, plan.size() - 1)]);
        branches.push_back(plan.back());
      }
      return;
    }
    if (b >= 0) {
      branches.erase(branches.begin() + b);  // nothing left to dig there
    }
  }
  plan.clear();
  fails++;
  if (fails > 20) {
    budget = 0;  // boxed in: the system is as big as it gets
  }
}

// When its digging is done, a worm keeps to its own tunnels
void Monster::wander_home(Map* map, Player *pl)
{
  if (path.empty()) {
    for (int tries = 0; tries < 10; tries++) {
      int x = nest_x + rng(-WORM_REACH_X, WORM_REACH_X);
      int y = nest_y + rng(-WORM_REACH_Y, WORM_REACH_Y);
      if (map->get_tile_id(x, y) == T_empty && (x != posx || y != posy)) {
        path = map->path(id, posx, posy, x, y);
        break;
      }
    }
    rest = rng(0, 3);  // worms are in no hurry
  }
  follow_path(map, pl);
}

void Monster::tunnel(Map* map, Player *pl)
{
  if (nest_x < 0) {
    nest_x = posx;
    nest_y = posy;
    budget = rng(25, 45);
  }
  if (plan.empty()) {
    plan_tunnel(map);
  }
  if (plan.empty()) {
    wander_home(map, pl);
    return;
  }
  Point p = plan[0];
  if (p.x == posx && p.y == posy) {
    plan.erase(plan.begin());
    return;
  }
  int dist = abs(p.x - posx) + abs(p.y - posy);
  if (dist > 1) {
// Not next to it: walk (or dig) there along a path
    if (path.empty() || path.back() != p) {
      path = map->path(id, posx, posy, p.x, p.y);
    }
    if (path.empty()) {
      plan.clear();
      return;
    }
    int oldx = posx, oldy = posy;
    follow_path(map, pl);
    // A path the worm cannot really climb leaves it where it was
    if (posx == oldx && posy == oldy && rest == 0) {
      stuck++;
      if (stuck > 3) {
        stuck = 0;
        plan.clear();
        path.clear();
        fails++;
      }
    } else {
      stuck = 0;
    }
    return;
  }
  if (!worm_can_enter(map, p.x, p.y)) {
    plan.clear();  // something changed; plan again next turn
    return;
  }
  path.clear();
  if (map->get_tile_data(p.x, p.y)->blocks) {
    if (budget <= 0) {
      plan.clear();  // its digging is done
      return;
    }
// A worm eats a cell of dirt in one go, then rests a moment
    Tile* t = map->get_tile(p.x, p.y);
    if (t->dig(t->hp)) {
      budget--;
      // A worm's burrow: the walls smoothed and stained brown
      t->sym.symbol = ',';
      t->sym.fg = c_brown;
      int bouldery = p.y - 1;
      while (map->get_tile_id(p.x, bouldery) == T_boulder) {
        map->add_falling(p.x, bouldery);
        bouldery--;
      }
    }
    rest = type->dig_delay - 1;
    return;
  }
  move(map, pl, p.x, p.y);
  if (posx == p.x && posy == p.y) {
    plan.erase(plan.begin());
  } else {
    // An open cell we could not step into (we would have to climb with
    // nothing to cling to): give the plan up.
    plan.clear();
  }
}
