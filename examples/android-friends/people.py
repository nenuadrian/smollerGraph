"""Writes the people the Friends app opens with, as facts for smollerGraph:
Elena, whose phone it is, the friends she has from school, university, work,
her climbing club, her years in London and her street, and the people each of
them knows. Each circle is made of groups, such as a class or a team, whose
people mostly know each other, and Elena was in one group of each. They're
made up, from two lists of names and a seeded random generator, so each run
writes the same people.

From this folder:

    python3 people.py app/assets/friends.txt
"""

import itertools
import random
import sys

SEED = 40
OWNER = "Elena Marin"
# Each circle, the city its people live in, how many there are, and how many
# of the people in her group Elena knows.
CIRCLES = [
    ("school", "Brasov", 70, 7),
    ("university", "Cluj-Napoca", 90, 8),
    ("work", "Bucharest", 110, 9),
    ("climbing", "Bucharest", 50, 6),
    ("london", "London", 80, 6),
    ("street", "Bucharest", 40, 5),
]
# How many people a group has, and how likely two of them are to know each
# other. Each person also knows a few others from anywhere in their circle,
# and some know someone from another circle.
GROUP = 12
KNOW_IN_GROUP = 0.5
FRIENDS_IN_CIRCLE = (1, 3)
FRIEND_ELSEWHERE = 0.3
FIRST = [
    "Alexandra", "Ana", "Andreea", "Andrei", "Bianca", "Bogdan", "Carmen",
    "Catalin", "Cristina", "Dan", "Daria", "Diana", "Eduard", "Emma",
    "Florin", "Gabriela", "George", "Ioana", "Irina", "James", "Laura",
    "Liam", "Lucia", "Marius", "Matei", "Mihai", "Mira", "Nadia", "Oana",
    "Olivia", "Paul", "Radu", "Raluca", "Sara", "Sofia", "Stefan", "Teodora",
    "Tom", "Vlad", "Zara",
]
LAST = [
    "Albu", "Barbu", "Brown", "Ciobanu", "Constantin", "Dima", "Dobre",
    "Dumitru", "Florea", "Georgescu", "Ionescu", "Lazar", "Matei", "Mihai",
    "Moldovan", "Munteanu", "Nistor", "Oprea", "Patel", "Popa", "Preda",
    "Radu", "Rusu", "Serban", "Smith", "Stan", "Stoica", "Tudor", "Vasile",
    "Walsh",
]


def people(rng):
    """Returns the people, each a name and a city, and the friendships, each
    the two people's names, with Elena first."""
    # Elena's name isn't one of these, so nobody else has it.
    everyone = [f"{first} {last}" for first in FIRST for last in LAST]
    names = rng.sample(everyone, sum(size for _, _, size, _ in CIRCLES))
    nodes = [(OWNER, "Bucharest")]
    circles = []
    for _, city, size, _ in CIRCLES:
        members = [names.pop() for _ in range(size)]
        nodes += [(name, city) for name in members]
        circles.append(members)

    pairs = set()
    friendships = []

    def befriend(a, b):
        if a != b and (a, b) not in pairs and (b, a) not in pairs:
            pairs.add((a, b))
            friendships.append((a, b))

    # Elena's group in each circle is its first.
    for members, (_, _, _, known) in zip(circles, CIRCLES):
        for name in rng.sample(members[:GROUP], known):
            befriend(OWNER, name)
    for i, members in enumerate(circles):
        for start in range(0, len(members), GROUP):
            group = members[start:start + GROUP]
            for a, b in itertools.combinations(group, 2):
                if rng.random() < KNOW_IN_GROUP:
                    befriend(a, b)
        for name in members:
            for other in rng.sample(members, rng.randint(*FRIENDS_IN_CIRCLE)):
                befriend(name, other)
            if rng.random() < FRIEND_ELSEWHERE:
                elsewhere = circles[rng.choice(
                    [j for j in range(len(circles)) if j != i])]
                befriend(name, rng.choice(elsewhere))
    return nodes, friendships


def email(name):
    return name.lower().replace(" ", ".") + "@example.com"


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: python3 people.py <facts file>")
    nodes, friendships = people(random.Random(SEED))
    with open(sys.argv[1], "w", encoding="utf-8") as out:
        out.write(
            "# The people the Friends app opens with, written by people.py:\n"
            "# Elena, whose phone it is, her friends, and the people they\n"
            "# know, all made up.\n"
        )
        for name, city in nodes:
            out.write(f"({name}:Person {{city: '{city}', "
                      f"email: '{email(name)}'}})\n")
        for a, b in friendships:
            out.write(f"({a})-[:KNOWS]->({b})\n")


if __name__ == "__main__":
    main()
