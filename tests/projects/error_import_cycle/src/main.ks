// import の循環（shapes.circle → shapes.square → shapes.circle）はエラー
import shapes.circle;

void main() {
    println(circle.circle_sides());
}
