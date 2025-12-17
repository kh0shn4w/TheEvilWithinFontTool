# The Evil Within Font Tool

**Author:** Ameer Xoshnaw  
**Version:** 1.0  

## Description
A specialized tool designed for **The Evil Within 1 & 2** (PlayStation versions) to handle font texture modification. This tool allows modders and translators to easily export proprietary `.bimage` texture files to standard `.png` images for editing, and import `.dds` textures back into the game's native `.bimage` format.

## Features
- **Extract BIMAGE to PNG:** Automatically decompresses DXT5 texture data from `.bimage` files and saves them as editable `.png` images.
- **Convert DDS to BIMAGE:** Repacks standard `.dds` (DXT5) files back into the `.bimage` format required by the game.
- **Selective Processing:** Choose to process all files in the directory or specific files via an interactive console menu.
- **Standalone:** No external dependencies or installation required.

## How to Use
1. Place `EvilWithinFontToolAmeer.exe` in the same folder as your `.bimage` or `.dds` files.
2. Run the executable.
3. Use the menu to select an operation:
   - Press `1` to extract all `.bimage` files to `.png`.
   - Press `2` to convert all `.dds` files back to `.bimage`.
   - Press `3` to select specific files from a list.
4. Extracted/Converted files will appear in the same directory.

## Technical Details
- **Input Format:** `.bimage` (The Evil Within proprietary texture format)
- **Output Format:** `.png` (Standard Image) / `.dds` (DirectDraw Surface)
- **Compression:** Handles DXT5 compression used by the game's font textures.

## Credits
Created by **Ameer Xoshnaw**.
