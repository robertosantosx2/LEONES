// SPDX-License-Identifier: Apache-2.0
#include "kvarn_mtp_ring_contract.hpp"
#include <iostream>
#include <stdexcept>
using namespace leones::kvarn::mtp;
static void check(bool v,const char*m){if(!v)throw std::runtime_error(m);}
int main(){try{
 RingContract ring(16,4);
 check(ring.restore_pages(16).empty(),"empty ring has no restorable pages");
 ring.append_committed(12);
 check(ring.committed_tokens()==12,"committed extent");
 check(ring.page_is_resident(0)&&ring.page_is_resident(1)&&ring.page_is_resident(2),"first three pages resident");
 check(!ring.page_is_resident(3),"unwritten page is not resident");
 auto pages=ring.restore_pages(8);
 check(pages.size()==2&&pages[0]==1&&pages[1]==2,"restore recent pages");
 ring.append_committed(8);
 check(ring.committed_tokens()==20,"ring wrap preserves monotonic logical extent");
 check(!ring.page_is_resident(0)&&ring.page_is_resident(4),"wrapped slot replaces old logical page");
 auto wrapped=ring.restore_pages(12);
 check(wrapped.size()==3&&wrapped[0]==2&&wrapped[2]==4,"restore spans wrapped ring window");
 bool bad=false;try{RingContract invalid(15,4);}catch(const std::invalid_argument&){bad=true;}
 check(bad,"non-page-aligned capacity rejected");
 std::cout<<"MTP ring contract: PASS\n";return 0;
}catch(const std::exception&e){std::cerr<<"MTP ring contract: FAIL: "<<e.what()<<"\n";return 1;}}
