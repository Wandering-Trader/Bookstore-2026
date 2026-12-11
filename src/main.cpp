#include<iostream>
#include "BookStore.hpp"
BookStore bookstore;
int main()
{
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    bookstore.run();
    return 0;
}

/*
su root sjtu
select 978-1
modify -price=12.34
show finance
import 10 100.00
show finance
show finance 1
show finance 0
show finance 9
buy 978-1 2
show finance
show finance 1
*/