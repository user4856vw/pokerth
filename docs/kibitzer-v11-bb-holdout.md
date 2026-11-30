# Prospective V11 BB confirmation
The rule is frozen at parent 71adfb2a960c53e97590f9662b3c46e047b56087.
2 hands x 9 depths (6..10 inclusive in half-BB steps) x 3 opponent
profiles x 2,000 deals = 108,000 fresh deals. All seeds new. Calls the actual
V11 eligibility/action function against V10, checks every forced state is
eligible and produces a call for the exact price; continuation remains V10.
No strategy tuning after seeing this holdout. Require 3SE lower bound
positive in all three profile aggregates, separately in integer and half-BB
subsets, and no cell with negative 3SE upper endpoint. No familywise claim
about individual cells. A failed gate does not imply every state unprofitable;
it prevents promoting this frozen candidate. Equal stacks, ten alive,
BTN minraise, folded SB, chip EV and default AI4 as before. No Android
integration equivalence asserted. Production branch unchanged.