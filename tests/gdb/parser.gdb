# Where the parser gives up on MATCH (a RETURN a.name: the token it stopped
# at, from an xmethod of libstdc++'s, and the tokens before and after it.
break Parser::Fail
run
print tokens_[next_]
print tokens_
kill
