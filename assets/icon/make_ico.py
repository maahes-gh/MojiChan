"""画像からアプリのアイコン(GUI/MojiChan.ico)を作ります。

mojichan.png        大きい表示用。背景が透明なPNG、512ピクセル以上を推奨します。
mojichan-small.png  40ピクセル以下の表示用。ファイルがなければ大きい絵を縮小します。

使い方(リポジトリの最上位で実行): python assets/icon/make_ico.py
必要なもの: Pillow(python -m pip install Pillow)
"""
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
OUTPUT = HERE.parent.parent / "GUI" / "MojiChan.ico"
SMALL_SIZES = (16, 20, 24, 32, 40)
LARGE_SIZES = (48, 64, 96, 128, 256)


def load(path):
    """周りの透明な部分を切り取り、正方形の中央に置きます。"""
    image = Image.open(path).convert("RGBA")
    box = image.getchannel("A").getbbox()
    if box is None:
        raise SystemExit(f"{path.name}に何も描かれていません。")
    image = image.crop(box)
    side = max(image.size)
    if side < LARGE_SIZES[-1]:
        print(f"{path.name}は{side}ピクセルです。大きく表示するとぼやけることがあります。")
    square = Image.new("RGBA", (side, side))
    square.paste(image, ((side - image.width) // 2, (side - image.height) // 2))
    return square


def main():
    large = load(HERE / "mojichan.png")
    small_path = HERE / "mojichan-small.png"
    small = load(small_path) if small_path.exists() else large
    frames = [small.resize((n, n), Image.LANCZOS) for n in SMALL_SIZES]
    frames += [large.resize((n, n), Image.LANCZOS) for n in LARGE_SIZES]
    frames[-1].save(OUTPUT, format="ICO", sizes=[f.size for f in frames], append_images=frames[:-1])
    print(f"アイコンを作成しました。 {OUTPUT}")


if __name__ == "__main__":
    main()
