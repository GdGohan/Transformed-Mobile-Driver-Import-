#include <string.h>
#include <math.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <float.h>
#include <malloc.h>
#include <vector>
#include <map>
#include <list>
#include <algorithm>
#include <string>
#include <unordered_map>
#include <set>
#include <chrono>
static_assert(sizeof(std::vector<int>)==12,"vector");
int f(std::map<unsigned,std::string>& m){ std::vector<int> v; v.push_back(3); m[1]="x"; return (int)(v.size()+m.size()+sizeof(std::string)); }
