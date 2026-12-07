#include "dashboard_navigation.hpp"
#include <cassert>
#include <iostream>
int main(){
    using namespace unbound;DashboardNavigation n;
    // The two home controls form a vertical stack above the network panel.
    assert(n.action()==4&&!n.menuFocused());
    assert(n.move(button::Down)&&n.action()==1);
    assert(n.move(button::Up)&&n.action()==4);
    assert(n.move(button::Down)&&n.action()==1);
    assert(n.move(button::Down)&&n.action()==5);
    assert(!n.move(button::Down)&&n.action()==5);
    assert(n.move(button::Up)&&n.action()==1);
    assert(n.move(button::Up)&&n.action()==4);
    assert(n.move(button::Left)&&n.action()==0);
    assert(n.move(button::Right)&&n.action()==4);
    assert(n.move(button::Down)&&n.action()==1);
    assert(n.move(button::Left)&&n.action()==0);
    assert(n.move(button::Down)&&n.action()==5);
    n.move(button::B);assert(n.menuFocused());
    for(int i=0;i<5;++i)n.move(button::Down);
    assert(n.section()==5&&!n.move(button::Down));
    n.returnToMenu(99);assert(n.section()==0);
    n.selectAction(0);
    assert(n.move(button::Up,1)&&n.gameChoice()==1);
    assert(n.move(button::Left)&&n.gameChoice()==0);
    assert(n.move(button::B)&&n.gameChoice()==-1&&n.action()==0);
    n.returnToMenu(0);
    assert(n.move(button::Up,1)&&n.gameChoice()==1);
    assert(n.move(button::Down)&&n.gameChoice()==-1&&n.menuFocused());
    std::cout<<"Dashboard: Manage installation reachable below Launch with D-pad, vertical panel navigation, sidebar and game toggle passed\n";
}
