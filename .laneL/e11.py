FILES = {
'main.cpp': [
("""        std::cout << " (" << choice->min << " in all, each for a different one). The rest are sacrificed.\\n";
    } else""","""        std::cout << " (" << choice->min << " in all, each for a different one). The rest are sacrificed.\\n";
    } else if (choice->purpose == permanent_choice_purpose::pile) {
        std::cout << "Player " << player << ", choose the permanents of the first pile (-1 to stop). The rest "
                     "are the second pile.\\n";
    } else"""),
],
}
