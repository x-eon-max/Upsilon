# themes_manager.py
# Authors:
#   - Maxime "M4x1m3" FRIESS
#   - Quentin Guidee

import sys
import argparse
import os
import json
import shutil
import subprocess


def check_for_git():
    try:
        output = subprocess.check_output(["git", "--version"])
        return True
    except FileNotFoundError:
        print("ERROR: Git not found! Can't download theme from the internet.", file=sys.stderr)
        return False


def check_git_remote(remote_url):
    try:
        output = subprocess.check_output(["git", "ls-remote", remote_url], env=dict(os.environ, GIT_ASKPASS="/bin/true"), stderr=subprocess.PIPE)
        return True
    except subprocess.CalledProcessError:
        print("ERROR: Invalid remote " + remote_url + "!", file=os.stderr)
        return False


def git_pull(folder):
    try:
        print("Updating " + folder + "...", file=sys.stderr)
        output = subprocess.check_output(["git", "-C", folder, "pull"], env=dict(os.environ, GIT_ASKPASS="/bin/true"), stderr=subprocess.PIPE)
        return True
    except subprocess.CalledProcessError:
        return False


def git_clone(url, folder):
    try:
        print("Cloning " + url + " into " + folder + "...", file=sys.stderr)
        output = subprocess.check_output(["git", "clone", url, folder, "--recurse-submodules"], env=dict(os.environ, GIT_ASKPASS="/bin/true"), stderr=subprocess.PIPE)
        return True
    except subprocess.CalledProcessError:
        return False


def get_icons_list():
    """
    Load icon list from file
    """
    with open(os.path.dirname(os.path.realpath(__file__)) + os.path.sep + "icons.json", "r") as json_file:
        data = json.load(json_file)

    return data


def get_data(theme, path):
    """
    Load theme from file
    """
    try:
        with open(path + os.path.sep + theme + ".json", "r") as json_file:
            data = json.load(json_file)
    except FileNotFoundError:
        print("ERROR: Theme " + theme + " doesn't exist!", file=sys.stderr)
        sys.exit(3)

    return data

def theme_to_dict(data):
    r = {}
    for key in data["colors"].keys():
        if type(data["colors"][key]) is str:
            r[key]=data["colors"][key]
        else:
            for sub_key in data["colors"][key].keys():
                r[key+sub_key] = data["colors"][key][sub_key]
    return r
        
DEFAULT_COLORS = {
    "YellowDark": "ffb734",
    "YellowLight": "ffcc7b",
    "PurpleBright": "656975",
    "PurpleDark": "414147",
    "GrayWhite": "f5f5f5",
    "GrayBright": "ececec",
    "GrayMiddle": "d9d9d9",
    "GrayDark": "a7a7a7",
    "GrayVeryDark": "8c8c8c",
    "Select": "d4d7e0",
    "SelectDark": "b0b8d8",
    "WallScreen": "f7f9fa",
    "WallScreenDark": "e0e6ed",
    "SubTab": "b8bbc5",
    "LowBattery": "f30211",
    "Red": "ff000c",
    "RedLight": "fe6363",
    "Magenta": "ff0588",
    "Turquoise": "60c1ec",
    "Pink": "ffabb6",
    "Blue": "5075f2",
    "BlueLight": "718fee",
    "Orange": "fe871f",
    "Green": "50c102",
    "GreenLight": "52db8f",
    "Brown": "8d7350",
    "Purple": "6e2d79",
    "BlueishGrey": "919ea4",
    "Cyan": "00ffff",
}

DATA_COLOR_KEYS = ["Red", "Blue", "Green", "YellowDark", "Magenta", "Turquoise", "Pink", "Orange"]
DATA_COLOR_LIGHT_KEYS = ["RedLight", "BlueLight", "GreenLight", "YellowLight"]
ATOM_COLOR_KEYS = [
    "AtomUnknown", "AtomAlkaliMetal", "AtomAlkaliEarthMetal", "AtomLanthanide", "AtomActinide", "AtomTransitionMetal",
    "AtomPostTransitionMetal", "AtomMetalloid", "AtomHalogen", "AtomReactiveNonmetal", "AtomNobleGas"
]

PREFERRED_THEME_ORDER = [
    "upsilon_light",
    "upsilon_dark",
    "omega_light",
    "omega_dark",
    "epsilon_light",
    "epsilon_dark",
    "nord_dark",
    "dracula",
]


def resolve_theme_colors(data, local_path):
    colors = dict(DEFAULT_COLORS)
    colors.update(theme_to_dict(get_data("upsilon_light", local_path)))
    colors.update(theme_to_dict(data))
    return colors


def collect_all_themes(primary_theme, primary_data, local_path):
    """
    Build the ordered list of (theme_id, display_name, resolved_colors) with
    primary_theme always first (index 0).
    """
    themes = []
    seen = set()

    def add_theme(theme_id, data):
        if theme_id in seen:
            return
        seen.add(theme_id)
        name = data.get("name", theme_id)
        themes.append((theme_id, name, resolve_theme_colors(data, local_path)))

    add_theme(primary_theme, primary_data)

    available = {}
    for file_info in sorted(os.listdir(local_path)):
        if file_info.endswith(".json"):
            tid = os.path.splitext(file_info)[0]
            available[tid] = file_info

    for tid in PREFERRED_THEME_ORDER:
        if tid in available and tid not in seen:
            add_theme(tid, get_data(tid, local_path))

    for tid in sorted(available.keys()):
        if tid not in seen:
            add_theme(tid, get_data(tid, local_path))

    return themes


def write_palette_h(themes, file_p):
    """
    Write the header to file_p
    """
    keys = list(themes[0][2].keys())
    file_p.write("#ifndef ESCHER_PALETTE_H\n")
    file_p.write("#define ESCHER_PALETTE_H\n\n")
    file_p.write("#include <kandinsky/color.h>\n")
    file_p.write("#include <stddef.h>\n\n")
    file_p.write("class Palette {\n")
    file_p.write("public:\n")

    for key in keys:
        file_p.write("  static KDColor " + key + ";\n")

    file_p.write("  static KDColor DataColor[" + str(len(DATA_COLOR_KEYS)) + "];\n")
    file_p.write("  static KDColor DataColorLight[" + str(len(DATA_COLOR_LIGHT_KEYS)) + "];\n")
    file_p.write("  static KDColor AtomColor[" + str(len(ATOM_COLOR_KEYS)) + "];\n\n")

    file_p.write("  constexpr static size_t numberOfDataColors() { return sizeof(DataColor)/sizeof(KDColor); }\n")
    file_p.write("  constexpr static size_t numberOfLightDataColors() { return sizeof(DataColorLight)/sizeof(KDColor); }\n")
    file_p.write("  static KDColor nextDataColor(int * colorIndex);\n\n")

    file_p.write("  constexpr static int NumberOfThemes = " + str(len(themes)) + ";\n")
    file_p.write("  static int currentThemeIndex();\n")
    file_p.write("  static const char * themeNameAtIndex(int index);\n")
    file_p.write("  static KDColor themeToolbarColor(int index);\n")
    file_p.write("  static KDColor themeBackgroundColor(int index);\n")
    file_p.write("  static KDColor themeAccentColor(int index);\n")
    file_p.write("  static void setTheme(int index);\n")
    file_p.write("};\n\n")

    file_p.write("#endif\n")


def write_palette_cpp(themes, file_p):
    """
    Write the runtime theme table and active palette definitions to file_p.
    All static variables are constant-initialized to guarantee zero .init_array constructors.
    """
    keys = list(themes[0][2].keys())
    default_colors = themes[0][2]

    file_p.write("#include <escher/palette.h>\n\n")

    for key in keys:
        file_p.write("KDColor Palette::" + key + " = KDColor::RGB24(0x" + default_colors[key] + ");\n")

    file_p.write("\nKDColor Palette::DataColor[" + str(len(DATA_COLOR_KEYS)) + "] = {\n  ")
    file_p.write(", ".join("KDColor::RGB24(0x" + default_colors[k] + ")" for k in DATA_COLOR_KEYS))
    file_p.write("\n};\n")

    file_p.write("KDColor Palette::DataColorLight[" + str(len(DATA_COLOR_LIGHT_KEYS)) + "] = {\n  ")
    file_p.write(", ".join("KDColor::RGB24(0x" + default_colors[k] + ")" for k in DATA_COLOR_LIGHT_KEYS))
    file_p.write("\n};\n")

    file_p.write("KDColor Palette::AtomColor[" + str(len(ATOM_COLOR_KEYS)) + "] = {\n  ")
    file_p.write(", ".join("KDColor::RGB24(0x" + default_colors[k] + ")" for k in ATOM_COLOR_KEYS))
    file_p.write("\n};\n\n")

    file_p.write("namespace {\n\n")
    file_p.write("constexpr int k_numberOfColors = " + str(len(keys)) + ";\n\n")
    file_p.write("struct ThemeEntry {\n")
    file_p.write("  const char * name;\n")
    file_p.write("  KDColor toolbarColor;\n")
    file_p.write("  KDColor backgroundColor;\n")
    file_p.write("  KDColor accentColor;\n")
    file_p.write("  KDColor colors[k_numberOfColors];\n")
    file_p.write("};\n\n")

    file_p.write("constexpr ThemeEntry k_themes[Palette::NumberOfThemes] = {\n")
    for tid, name, colors in themes:
        escaped_name = name.replace("\\", "\\\\").replace('"', '\\"')
        file_p.write("  {\n")
        file_p.write('    "' + escaped_name + '",\n')
        file_p.write("    KDColor::RGB24(0x" + colors["Toolbar"] + "),\n")
        file_p.write("    KDColor::RGB24(0x" + colors["BackgroundHard"] + "),\n")
        file_p.write("    KDColor::RGB24(0x" + colors["Control"] + "),\n")
        file_p.write("    {\n")
        for i in range(0, len(keys), 6):
            chunk = keys[i:i + 6]
            file_p.write("      " + ", ".join("KDColor::RGB24(0x" + colors[k] + ")" for k in chunk) + ",\n")
        file_p.write("    }\n")
        file_p.write("  },\n")
    file_p.write("};\n\n")

    file_p.write("int s_currentThemeIndex = 0;\n\n")
    file_p.write("} // namespace\n\n")

    file_p.write("int Palette::currentThemeIndex() {\n")
    file_p.write("  return s_currentThemeIndex;\n")
    file_p.write("}\n\n")

    file_p.write("const char * Palette::themeNameAtIndex(int index) {\n")
    file_p.write("  if (index < 0 || index >= NumberOfThemes) {\n")
    file_p.write("    index = 0;\n")
    file_p.write("  }\n")
    file_p.write("  return k_themes[index].name;\n")
    file_p.write("}\n\n")

    file_p.write("KDColor Palette::themeToolbarColor(int index) {\n")
    file_p.write("  if (index < 0 || index >= NumberOfThemes) {\n")
    file_p.write("    index = 0;\n")
    file_p.write("  }\n")
    file_p.write("  return k_themes[index].toolbarColor;\n")
    file_p.write("}\n\n")

    file_p.write("KDColor Palette::themeBackgroundColor(int index) {\n")
    file_p.write("  if (index < 0 || index >= NumberOfThemes) {\n")
    file_p.write("    index = 0;\n")
    file_p.write("  }\n")
    file_p.write("  return k_themes[index].backgroundColor;\n")
    file_p.write("}\n\n")

    file_p.write("KDColor Palette::themeAccentColor(int index) {\n")
    file_p.write("  if (index < 0 || index >= NumberOfThemes) {\n")
    file_p.write("    index = 0;\n")
    file_p.write("  }\n")
    file_p.write("  return k_themes[index].accentColor;\n")
    file_p.write("}\n\n")

    file_p.write("void Palette::setTheme(int index) {\n")
    file_p.write("  if (index < 0 || index >= NumberOfThemes) {\n")
    file_p.write("    return;\n")
    file_p.write("  }\n")
    file_p.write("  s_currentThemeIndex = index;\n")
    file_p.write("  const KDColor * c = k_themes[index].colors;\n")
    for idx, key in enumerate(keys):
        file_p.write("  " + key + " = c[" + str(idx) + "];\n")
    for idx, key in enumerate(DATA_COLOR_KEYS):
        file_p.write("  DataColor[" + str(idx) + "] = " + key + ";\n")
    for idx, key in enumerate(DATA_COLOR_LIGHT_KEYS):
        file_p.write("  DataColorLight[" + str(idx) + "] = " + key + ";\n")
    for idx, key in enumerate(ATOM_COLOR_KEYS):
        file_p.write("  AtomColor[" + str(idx) + "] = " + key + ";\n")
    file_p.write("}\n")


def handle_git(args):
    output_folder = os.path.basename(args.repo)
    output_folder = output_folder[:-4] if output_folder.endswith(".git") else output_folder  # Remove .git extension if present.

    output_path = os.path.dirname(os.path.realpath(__file__)) + os.path.sep + "themes" + os.path.sep + "git" + os.path.sep + output_folder

    if (not args.icon):  # Assume .h is called before icons, avoiding lot of pull for nothing.
        if (os.path.exists(output_path)):  # If directory exists, try to pull
            if (not git_pull(output_path)):  # If can't pull, delete and re-clone.
                shutil.rmtree(output_path)
                git_clone(args.repo, output_path)
        else:  # If directory doesn't exist, clone.
            git_clone(args.repo, output_path)

    handle_theme(args, output_path)


def handle_theme(args, path):
    data = get_data(args.theme, path)

    if (args.icon):
        # Get the icon in the icon theme folder
        icons = get_icons_list()

        icon_path = path + os.path.sep + data["icons"] + os.path.sep + icons[args.output.replace(args.build_dir, "")]

        # Check if the file exists
        if os.path.isfile(icon_path):
            # If yes, copy from theme
            shutil.copyfile(icon_path, args.output)
        else:
            # If no, copy from src
            print(" (!!)   Icon " + icons[args.output.replace(args.build_dir, "")] + " not found in icon theme " + data["icons"] + ". Using default!")
            shutil.copyfile(args.output.replace(args.build_dir, ""), args.output)
    else:
        local_path = os.path.dirname(os.path.realpath(__file__)) + os.path.sep + "themes" + os.path.sep + "local"
        themes = collect_all_themes(args.theme, data, local_path)
        if (args.stdout):
            if args.cpp:
                write_palette_cpp(themes, sys.stdout)
            else:
                write_palette_h(themes, sys.stdout)
        else:
            with open(args.output, "w") as palette_file:
                if args.cpp:
                    write_palette_cpp(themes, palette_file)
                else:
                    write_palette_h(themes, palette_file)


def main(args):
    if (args.list):
        print(" ==== Local themes ====")
        for file_info in os.listdir(os.path.dirname(os.path.realpath(__file__)) + os.path.sep + "themes" + os.path.sep + "local"):
            if (file_info.endswith(".json")):
                filename = os.path.splitext(file_info)[0]
                print(filename)
        sys.exit(0)
    else:
        if (args.theme == None or args.repo == None):
            print("Please specify repo and theme or use --list!", file=sys.stderr)
            sys.exit(2)

    if args.repo == "local":
        handle_theme(args, os.path.dirname(os.path.realpath(__file__)) + os.path.sep + "themes" + os.path.sep + "local")
    else:
        if check_for_git():
            if (check_git_remote(args.repo)):
                handle_git(args)
            else:
                sys.exit(5)
        else:
            sys.exit(6)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Process the themes.")
    parser.add_argument("repo", nargs="?", help="git remote from witch to get the themes from. Set to \"local\" for included themes")
    parser.add_argument("theme", nargs="?", help="the name of the theme")
    parser.add_argument("output", nargs="?", help="path to the output header file")
    parser.add_argument("build_dir", nargs="?", help="path to the output folder")
    parser.add_argument("-l", "--list", help="list locals themes", action="store_true")
    parser.add_argument("-i", "--icon", help="outputs an icon instead of a header", action="store_true")
    parser.add_argument("--cpp", help="outputs palette_data.cpp instead of palette.h", action="store_true")
    parser.add_argument("--stdout", help="print palette.h to stdout", action="store_true")

    args = parser.parse_args()
    main(args)
