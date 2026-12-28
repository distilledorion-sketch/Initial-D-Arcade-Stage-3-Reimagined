#include "../src/character_names.h"
#include <iostream>
#include <stdexcept>
#include <string>

int main() try {
    using idas3::withCharacterNames;
    auto same=[](std::string_view in,std::string_view want){
        const auto got=withCharacterNames(in);
        if(got!=want)throw std::runtime_error(std::string(in)+" became "+got);
    };
    same("*WHAT'S UP, TAK?\n","*WHAT'S UP, TAK?\n");
    if(idas3::characterNamesActive())throw std::runtime_error("Rules without a file");
    idas3::setCharacterNameRules("\xef\xbb\xbf# comment\r\nTAK = Takumi\r\nAKI=WATARU # note\nK.T. = KEISUKE\nRY = RYOSUKE\n"
        "TOUCH = TACHI\nIN TOUCH = IN TOUCH\nbroken line\n = X\nWATARU = WRONG\nBAD = \x01\n");
    same("*WHAT'S UP, TAK?\n","*WHAT'S UP, TAKUMI?\n");
    same("TAK...TAK'S TAKE TAK","TAKUMI...TAKUMI'S TAKE TAKUMI");
    same("AKI IS IN AKINA","WATARU IS IN AKINA");
    same("K.T....AND K.T.'S FD, K.T.!!","KEISUKE...AND KEISUKE'S FD, KEISUKE!!");
    same("EVERY COUNTRY, RY","EVERY COUNTRY, RYOSUKE");
    same("WE GET IN TOUCH WITH TOUCH","WE GET IN TOUCH WITH TACHI");
    same("BAD","BAD");
    same("","");
    idas3::setCharacterNameRules({});
    same("TAK","TAK");
    std::cout<<"Character names passed whole-word, phrase, punctuation and off checks.\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
