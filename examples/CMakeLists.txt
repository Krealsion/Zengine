# One small game for each thing a guide shows, each played by a test of its own.
#
# `.\play controls`, from the top of the repository, builds one and plays it.
zen_add_game(settings settings.cpp)
zen_add_game(controls controls.cpp)
zen_add_game(garden garden.cpp)

# A game that speaks with a weave of its own library, which is loaded beside it.
zen_add_weave(riddler riddler.cpp)
zen_add_game(riddles riddles.cpp WEAVES riddler=riddler)

# The starter is a project of its own; its test is run here too.
zen_add_test(test-starter ../starter/test.cpp)

foreach(example IN ITEMS settings controls garden riddles)
  zen_add_test(test-${example} test_${example}.cpp)
  # The program as a person starts it, with its code loaded from its library, and no window. What a
  # game throws, what cannot be loaded or read, and what the memory check finds, is said in these
  # words.
  add_test(NAME run-${example} COMMAND ${example} --headless --after 1)
  set_tests_properties(run-${example} PROPERTIES FAIL_REGULAR_EXPRESSION
    "In [A-Z];Drawing [A-Z];Starting the game;could not;threw;AddressSanitizer")
endforeach()
# The two sides really spoke: these words are logged when the riddler's message arrives.
set_tests_properties(run-riddles PROPERTIES PASS_REGULAR_EXPRESSION "Riddle 1 came")
