FILES = {
'tests/cube_stage7o_tests.cpp': [
("""token->source->token_colors == "W",""", """printed_colors(token->source) == color_bit(card_color::white),"""),
("""token->source->token_colors == "UR",""", """printed_colors(token->source) == (color_bit(card_color::blue) | color_bit(card_color::red)),"""),
],
}
