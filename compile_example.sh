g++ -Wall --std=c++11 -o bin/lru-config1 example/lru.cc lib/config1.a
g++ -Wall --std=c++11 -o bin/lru-config2 example/lru.cc lib/config2.a

g++ -Wall --std=c++11 -o bin/ship++-config1 example/ship++.cc lib/config1.a
g++ -Wall --std=c++11 -o bin/ship++-config2 example/ship++.cc lib/config2.a

g++ -Wall -O3 --std=c++11 -o bin/prob1a-config1 example/prob1a.cc lib/config1.a
g++ -Wall -O3 --std=c++11 -o bin/prob1b-config1 example/prob1b.cc lib/config1.a
g++ -Wall -O3 --std=c++11 -o bin/prob2-config1 example/prob2.cc lib/config1.a


g++ -Wall -O3 --std=c++11 -o bin/1bit-rand-lru-config1 example/prob2_1bit_rand_lru.cc lib/config1.a
g++ -Wall -O3 --std=c++11 -o bin/set-dueling-config1 example/prob2_set_dueling.cc lib/config1.a
g++ -Wall -O3 --std=c++11 -o bin/tagged-period-config1 example/prob2_tagged_period.cc lib/config1.a
