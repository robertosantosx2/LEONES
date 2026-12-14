// SPDX-License-Identifier: Apache-2.0
#include "kvarn_radix_cow_contract.hpp"
#include <iostream>
#include <stdexcept>
using namespace leones::kvarn::radix;
static void check(bool v,const char*m){if(!v)throw std::runtime_error(m);}
int main(){try{
 CowTileContract arena;
 std::array<std::vector<std::uint8_t>,2> halves{{{1,2,3},{4,5,6}}};
 bool failed=false;try{arena.publish_tile(7,halves,true);}catch(const std::runtime_error&){failed=true;}
 check(failed,"injected failure reported");
 bool missing=false;try{(void)arena.mapping(7);}catch(const std::out_of_range&){missing=true;}
 check(missing,"failed publication exposes neither half");
 const auto gen=arena.publish_tile(7,halves);
 check(arena.tile_is_atomic(7),"published tile has one generation");
 const auto original=arena.mapping(7);
 arena.share_prefix(7,8);
 arena.detach_for_write(8);
 const auto detached=arena.mapping(8);
 check(detached[0]!=original[0]&&detached[1]!=original[1],"both macro-pages detached");
 check(arena.tile_is_atomic(8),"CoW detach remains generation atomic");
 check(arena.mapping(7)==original,"prefix owner retains original pages");
 check(arena.page(original[0]).refs==1&&arena.page(original[1]).refs==1,"original refcounts decremented");
 check(arena.page(detached[0]).generation==arena.page(detached[1]).generation,"detached halves share generation");
 check(arena.page(original[0]).generation==gen,"original generation unchanged");
 std::cout<<"Radix CoW tile contract: PASS\n";return 0;
}catch(const std::exception&e){std::cerr<<"Radix CoW tile contract: FAIL: "<<e.what()<<"\n";return 1;}}
