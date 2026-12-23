#include "ChainName.h"

namespace shapershell
{
const juce::StringArray& chainAdjectives()
{
    static const auto words = juce::StringArray::fromTokens (
        "Acid Amber Analog Ancient Arctic Astral Atomic Autumn Binary Blazing Bold Brave Bright "
        "Burning Calm Carbon Chaotic Chrome Cobalt Copper Coral Cosmic Crimson Cryptic Crystal Daring "
        "Dark Deep Digital Distant Drifting Dusty Electric Emerald Endless Eternal Fearless Feral "
        "Floating Foggy Fractal Frozen Ghostly Gilded Glowing Golden Hidden Hollow Hyper Hypnotic Icy "
        "Indigo Infinite Infrared Iron Ivory Jade Kinetic Laser Lucid Lucky Lunar Magnetic Mellow "
        "Midnight Misty Molten Mystic Neon Nimble Noble Nocturnal Northern Obsidian Onyx Phantom "
        "Plasma Polar Psychic Quantum Quiet Radiant Rapid Razor Restless Roaming Royal Ruby Rustic "
        "Sapphire Savage Scarlet Secret Seismic Shadow Shining Silent Silver Smoky Snowy Solar Sonic "
        "Spinning Static Stellar Stormy Sunken Sunny Swift Synthetic Thermal Tidal Toxic Turbo "
        "Twisted Ultra Vapor Velvet Violet Vivid Volatile Wandering Warped Wild Winter", false);
    return words;
}

const juce::StringArray& chainNouns()
{
    static const auto words = juce::StringArray::fromTokens (
        "Abyss Anchor Android Antenna Arcade Arrow Asteroid Aurora Avalanche Beacon Bear Bison "
        "Blizzard Breeze Canyon Castle Catalyst Cathedral Cedar Chamber Cipher Circuit Cloud Cobra "
        "Comet Compass Condor Core Coyote Crane Crater Creek Cyclone Delta Desert Dolphin "
        "Dragon Dune Dynamo Eagle Echo Eclipse Ember Engine Falcon Fjord Flare Forest Fox Fusion "
        "Galaxy Garden Generator Glacier Gravity Grove Harbor Hawk Heron Horizon Hornet Hurricane "
        "Hydra Inferno Island Jaguar Jungle Karma Kite Kraken Labyrinth Lagoon Lantern Lightning Lion "
        "Lotus Lynx Machine Mammoth Mantis Maple Matrix Meadow Meteor Mirage Mirror Monolith Moon "
        "Mosaic Mountain Nebula Nova Oasis Obelisk Ocean Odyssey Oracle Orbit Orchid Owl Palace Panda "
        "Panther Paradox Particle Phoenix Photon Pine Planet Portal Prairie Prism Pulsar Pulse Puma "
        "Pyramid Python Quartz Raven Reactor Reef Riddle Ridge Rift Ripple River Rocket Satellite "
        "Scorpion Serpent Shard Signal Sparrow Specter Sphinx Spiral Star Summit Supernova Surge "
        "Tempest Temple Thunder Tiger Titan Tower Tremor Tundra Tunnel Valley Vault Viper "
        "Volcano Voltage Vortex Voyage Waterfall Wave Willow Wolf Wormhole Zenith Zephyr", false);
    return words;
}

juce::String makeChainName (juce::Random& rng, const std::function<bool (const juce::String&)>& taken)
{
    auto pick = [&rng] (const juce::StringArray& words) { return words[rng.nextInt (words.size())]; };
    juce::String name;
    for (int tries = 0; tries < 100; ++tries)
    {
        name = pick (chainAdjectives()) + " " + pick (chainNouns());
        if (! taken (name)) return name;
    }
    for (int n = 2;; ++n)   // nearly every pairing is in use
        if (const auto numbered = name + " " + juce::String (n); ! taken (numbered)) return numbered;
}
}
