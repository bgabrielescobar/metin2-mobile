#include <m2/input/SwordCombo.h>
#include <iostream>
#include <iomanip>
int main(){
 using namespace m2::input;
 std::cout<<std::setprecision(10);
 for(unsigned race:{0u,4u})for(auto s:{SwordStyle::OneHand,SwordStyle::TwoHand}){
  unsigned n=0;
  for(auto t:SwordComboForRace(race,s))
   std::cout<<race<<" "<<(s==SwordStyle::TwoHand)<<" "<<++n<<" "<<t.duration<<" "<<t.impact<<" "<<t.preInput<<" "<<t.directInput<<" "<<t.inputLimit<<"\n";
 }
}
