# The graph, a node's record, two of its properties, the first a string and
# the next a whole number, its newest relationship out, and the frames of the
# nodes' buffer pool, where WHERE reads the field mouse's weight.
break smollergraph::Graph::FindProperty if node == 2
run
print *this
print this->node(2)
print property(this->node(2).first_property)
print property(property(this->node(2).first_property).next)
print relationship(this->node(2).first_out)
print nodes_.pool_.frames_
kill
