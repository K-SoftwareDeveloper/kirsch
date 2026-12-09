// weak T?: 対象を生かしておかない参照。対象が壊れると null になる
class Owner {
    public string name;
    public Pet? pet;

    public ~Owner() {
        println("-{name}");
    }
};

class Pet {
    public string name;
    // 飼い主を強い参照で持つと循環して、どちらも壊れなくなる
    public weak Owner? owner;

    public ~Pet() {
        println("-{name}");
    }

    public string describe() const {
        if (Owner o = owner) {
            return "{name} (owner: {o.name})";
        }
        return "{name} (no owner)";
    }
};

void main() {
    Pet? kept = null;
    {
        Owner alice = Owner("alice");
        Pet tama = Pet("tama");
        alice.pet = tama;
        tama.owner = alice;
        println(tama.describe()); // expect: tama (owner: alice)
        println(tama.owner?.pet?.name ?? "?"); // expect: tama
        kept = tama;
    } // expect: -alice
    if (Pet p = kept) {
        println(p.describe()); // expect: tama (no owner)
        p.owner = null;
    }
    kept = null; // expect: -tama
    println("end"); // expect: end
}
