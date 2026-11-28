#include "Downpour.h"

#include <string>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "ArenaPresets.h"
#include "Diag.h"
#include "Glyphs.h"
#include "Shaders.h"

namespace downpour
{
namespace
{
/// The stream texture is laid out as rows of this many texels. Wide enough that
/// a million-codepoint document is under a thousand rows, narrow enough to stay
/// well inside GL_MAX_TEXTURE_SIZE on anything that runs Resolume.
constexpr int kStreamWidth = 1024;

int OptionFromParam( float value, int count )
{
	const int index = static_cast< int >( std::lround( value ) );
	return std::max( 0, std::min( count - 1, index ) );
}

/// Frames that must agree before the host's clock unit is settled.
constexpr int kClockVotes = 4;

/// Wall clock, to calibrate the host's against. Steady rather than system, so
/// nothing here moves if the machine's clock is corrected.
double wallSeconds()
{
	using namespace std::chrono;
	static const steady_clock::time_point start = steady_clock::now();
	return duration_cast< duration< double > >( steady_clock::now() - start ).count();
}
} // namespace

// The buttons are declared one per link, so the run in the enum and the run the
// block actually has must agree. They diverge the day somebody writes a user
// guide, and this is what says so.
static_assert( PT_COUNT - PT_ABOUT_TEXT == stoatworks::about::kParamCount,
               "the About run no longer matches StoatworksAbout.h -- "
               "add or remove a PT_ABOUT_BUTTON_n to match" );

DownpourPlugin::DownpourPlugin( bool overInput_ ) :
	overInput( overInput_ )
{
	diag::init();
	stoatworks::arena_presets::installBundled( &diag::info );

	// A source takes no input; an effect takes exactly one. Getting this wrong
	// is not a compile error -- Resolume simply files the plugin under the
	// wrong tab and hands it a texture it was not expecting.
	SetMinInputs( overInput ? 1 : 0 );
	SetMaxInputs( overInput ? 1 : 0 );

	//---------------------------------------------------------------------
	// Defaults.
	//
	// They add up to green katakana on black at sixty columns, because a
	// generator that needs four sliders found before it looks like anything is
	// a generator nobody keeps. Every one of these is read back out through
	// GetFloatParameter, so these assignments are what the host is told.
	//---------------------------------------------------------------------
	params[ PT_SPEED ]     = 0.52f;// ~5.2 rows/sec — kMutateReferenceSpeed is this value
	params[ PT_DIRECTION ] = static_cast< float >( Direction::Down );
	params[ PT_COLUMNS ]   = 0.59f;// ~60 columns
	params[ PT_TRAIL ]     = 0.43f;
	params[ PT_DENSITY ]   = 0.85f;
	params[ PT_MUTATE ]    = 0.55f;
	params[ PT_FALLOFF ]   = 0.62f;
	params[ PT_SEED ]      = 0.0f;

	params[ PT_SOURCE ]  = static_cast< float >( Source::Junk );
	params[ PT_CHARSET ] = static_cast< float >( CharSet::KatakanaDigits );
	params[ PT_MIRROR ]  = 1.0f;// the film's glyphs are mirrored

	params[ PT_FONT ]        = 0.0f;
	params[ PT_GLYPH_SCALE ] = 0.75f;// 1.0, see GlyphScaleFromParam

	params[ PT_TEXT_R ]       = 0.30f;
	params[ PT_TEXT_G ]       = 1.00f;
	params[ PT_TEXT_B ]       = 0.42f;
	params[ PT_TEXT_OPACITY ] = 1.0f;
	params[ PT_HEAD_R ]       = 0.82f;
	params[ PT_HEAD_G ]       = 1.00f;
	params[ PT_HEAD_B ]       = 0.88f;
	params[ PT_HEAD_BOOST ]   = 1.0f;
	params[ PT_BACK_R ]       = 0.0f;
	params[ PT_BACK_G ]       = 0.04f;
	params[ PT_BACK_B ]       = 0.01f;
	params[ PT_BACK_OPACITY ] = 1.0f;
	params[ PT_GLOW ]         = 0.25f;

	params[ PT_MIX ] = 1.0f;

	params[ PT_PRESET ] = 0.0f;//Custom: the sliders are the truth
	params[ PT_SYNC ]   = 0.0f;//Free: v0.1.0's behaviour, and the harness's
	params[ PT_AUDIO_LEVEL ] = 0.0f;

	customText = "Wake up...";

	//---------------------------------------------------------------------
	// Declaration.
	//
	// Every numeric parameter is a plain 0..1 float even where it stands for a
	// column count or a rate. SetParamInfo clamps an FF_TYPE_STANDARD default
	// into 0..1 *before* a range can be attached, so a parameter declared in
	// rows per second cannot declare a default in rows per second. The
	// conversions live in Controls.cpp.
	//---------------------------------------------------------------------
	SetParamInfof( PT_SPEED, "Speed", FF_TYPE_STANDARD );

	SetOptionParamInfo( PT_DIRECTION, "Direction", static_cast< int >( Direction::Count ), params[ PT_DIRECTION ] );
	SetParamElementInfo( PT_DIRECTION, 0, "Down", 0.0f );
	SetParamElementInfo( PT_DIRECTION, 1, "Up", 1.0f );
	SetParamElementInfo( PT_DIRECTION, 2, "Right", 2.0f );
	SetParamElementInfo( PT_DIRECTION, 3, "Left", 3.0f );

	SetParamInfof( PT_COLUMNS, "Columns", FF_TYPE_STANDARD );
	SetParamInfof( PT_TRAIL, "Trail", FF_TYPE_STANDARD );
	SetParamInfof( PT_DENSITY, "Density", FF_TYPE_STANDARD );
	SetParamInfof( PT_MUTATE, "Mutation", FF_TYPE_STANDARD );
	SetParamInfof( PT_FALLOFF, "Fade", FF_TYPE_STANDARD );
	SetParamInfof( PT_SEED, "Seed", FF_TYPE_STANDARD );

	SetOptionParamInfo( PT_SOURCE, "Source", static_cast< int >( Source::Count ), params[ PT_SOURCE ] );
	for( int i = 0; i < static_cast< int >( Source::Count ); ++i )
		SetParamElementInfo( PT_SOURCE, i, SourceName( static_cast< Source >( i ) ), static_cast< float >( i ) );

	SetOptionParamInfo( PT_CHARSET, "Characters", static_cast< int >( CharSet::Count ), params[ PT_CHARSET ] );
	for( int i = 0; i < static_cast< int >( CharSet::Count ); ++i )
		SetParamElementInfo( PT_CHARSET, i, CharSetName( static_cast< CharSet >( i ) ), static_cast< float >( i ) );

	// Left visible in every mode on purpose. A field that appears and
	// disappears as a neighbouring dropdown moves reads as a glitch, and this
	// way what you typed is still there when you come back to it.
	SetParamInfo( PT_CUSTOM_TEXT, "Custom Text", FF_TYPE_TEXT, customText.c_str() );
	SetFileParamInfo( PT_TEXT_FILE, "Text File", { "txt" }, "" );
	SetParamInfof( PT_MIRROR, "Mirror Glyphs", FF_TYPE_BOOLEAN );

	//---------------------------------------------------------------------
	// The font list is scanned here, once per instance. It has to be declared
	// in the constructor -- SetParamElementInfo is how a host learns a
	// dropdown's contents, and dynamic elements need Resolume 7.4.1, which is
	// a floor this plugin does not otherwise have. Each family's element
	// carries FontValue, not its position: a host saves the value, and a
	// position is a different family on the next rig.
	//---------------------------------------------------------------------
	const std::vector< FontFile >& fonts = InstalledFonts();
	const int fontCount = std::max( 1, static_cast< int >( fonts.size() ) + 1 );

	SetOptionParamInfo( PT_FONT, "Font", fontCount, params[ PT_FONT ] );
	SetParamElementInfo( PT_FONT, 0, "Built-in", 0.0f );
	for( size_t i = 0; i < fonts.size(); ++i )
		SetParamElementInfo( PT_FONT, static_cast< unsigned int >( i + 1 ), fonts[ i ].family.c_str(),
		                     FontValue( static_cast< int >( i ) ) );

	SetFileParamInfo( PT_FONT_FILE, "Font File", { "ttf", "otf", "ttc", "otc" }, "" );
	SetParamInfof( PT_GLYPH_SCALE, "Glyph Size", FF_TYPE_STANDARD );

	// Consecutive red/green/blue parameters are what a host needs to show a
	// colour swatch instead of three sliders, so the naming follows the SDK's
	// own convention rather than being tidied up.
	SetParamInfof( PT_TEXT_R, "Text", FF_TYPE_RED );
	SetParamInfof( PT_TEXT_G, "Text_Green", FF_TYPE_GREEN );
	SetParamInfof( PT_TEXT_B, "Text_Blue", FF_TYPE_BLUE );
	SetParamInfof( PT_TEXT_OPACITY, "Text Opacity", FF_TYPE_STANDARD );

	SetParamInfof( PT_HEAD_R, "Head", FF_TYPE_RED );
	SetParamInfof( PT_HEAD_G, "Head_Green", FF_TYPE_GREEN );
	SetParamInfof( PT_HEAD_B, "Head_Blue", FF_TYPE_BLUE );
	SetParamInfof( PT_HEAD_BOOST, "Head Boost", FF_TYPE_STANDARD );

	SetParamInfof( PT_BACK_R, "Background", FF_TYPE_RED );
	SetParamInfof( PT_BACK_G, "Background_Green", FF_TYPE_GREEN );
	SetParamInfof( PT_BACK_B, "Background_Blue", FF_TYPE_BLUE );
	SetParamInfof( PT_BACK_OPACITY, "Background Alpha", FF_TYPE_STANDARD );

	SetParamInfof( PT_GLOW, "Glow", FF_TYPE_STANDARD );
	SetParamInfof( PT_MIX, "Mix", FF_TYPE_STANDARD );

	// Factory presets. Element 0 is Custom; picking anything else copies that
	// preset's values into the covered parameters and raises value events so
	// the host re-reads the sliders. Editing a covered slider flips back to
	// Custom.
	SetOptionParamInfo( PT_PRESET, "Preset", 1 + presets::kCount, params[ PT_PRESET ] );
	SetParamElementInfo( PT_PRESET, 0, "Custom", 0.0f );
	for( int i = 0; i < presets::kCount; ++i )
		SetParamElementInfo( PT_PRESET, 1 + i, presets::kPresets[ i ].name, static_cast< float >( 1 + i ) );

	// What Speed and Mutation are measured against: per second (Free), or per
	// beat or per bar, locked to Resolume's BPM clock with the travel eased in
	// hard at the front of each interval so the rain kicks on the grid.
	SetOptionParamInfo( PT_SYNC, "Sync", static_cast< int >( SyncMode::Count ), params[ PT_SYNC ] );
	SetParamElementInfo( PT_SYNC, 0, "Free", 0.0f );
	SetParamElementInfo( PT_SYNC, 1, "Beat", 1.0f );
	SetParamElementInfo( PT_SYNC, 2, "Bar", 2.0f );

	// Audio. An FFT buffer: Resolume shows it as an audio-source picker and
	// writes one spectrum bin per element. Element defaults are zero on
	// purpose -- with no audio routed, Audio Level does nothing rather than
	// the rain twitching to a phantom signal.
	SetBufferParamInfo( PT_AUDIO, "Audio", kAudioBins, FF_USAGE_FFT );
	for( int i = 0; i < kAudioBins; ++i )
		SetParamElementInfo( PT_AUDIO, i, "", 0.0f );

	SetParamInfof( PT_AUDIO_LEVEL, "Audio Level", FF_TYPE_STANDARD );

	// Thirty parameters is well past the point where an ungrouped list in
	// somebody else's inspector stops being readable. SetParamGroup collapses
	// *runs* of same-group parameters, which is why the ids in Controls.h have
	// to stay in this order.
	for( unsigned int id = PT_SPEED; id <= PT_SEED; ++id )
		SetParamGroup( id, "Rain" );
	for( unsigned int id = PT_SOURCE; id <= PT_MIRROR; ++id )
		SetParamGroup( id, "Text" );
	for( unsigned int id = PT_FONT; id <= PT_GLYPH_SCALE; ++id )
		SetParamGroup( id, "Font" );
	for( unsigned int id = PT_TEXT_R; id <= PT_GLOW; ++id )
		SetParamGroup( id, "Colour" );
	SetParamGroup( PT_MIX, "Output" );
	SetParamGroup( PT_PRESET, "Preset" );
	// Not "Rain", where it logically belongs: SetParamGroup collapses *runs* of
	// consecutive ids, and PT_SYNC is appended, so it would show as a second
	// group also titled "Rain" -- which reads as a bug.
	SetParamGroup( PT_SYNC, "Tempo" );
	SetParamGroup( PT_AUDIO, "Audio" );
	SetParamGroup( PT_AUDIO_LEVEL, "Audio" );
	// The About block. Declared inline rather than through a helper, because
	// SetParamInfo is protected on CFFGLPlugin and nothing outside the class
	// can call it.
	SetParamInfo( PT_ABOUT_TEXT, "About", FF_TYPE_TEXT, stoatworks::about::defaultText() );
	{
		FFUInt32 aboutId = PT_ABOUT_TEXT + 1;
		for( const auto& b : stoatworks::about::buttons() )
			SetParamInfo( aboutId++, b.label, FF_TYPE_EVENT, false );
	}
	for( unsigned int id = PT_ABOUT_TEXT; id < PT_COUNT; ++id )
		SetParamGroup( id, "About" );

}

//---------------------------------------------------------------------------
// Parameters
//---------------------------------------------------------------------------
FFResult DownpourPlugin::SetFloatParameter( unsigned int index, float value )
{
	if( index >= PT_COUNT )
		return FF_FAIL;

	seedHostValues();

	// The About buttons open a browser and store nothing, so they are handled
	// before any of the bookkeeping below: pressing one is not the operator
	// editing a control.
	if( index >= PT_ABOUT_TEXT )
		return stoatworks::about::handleParam( index - PT_ABOUT_TEXT, value ) ? FF_SUCCESS : FF_FAIL;

	if( index == PT_PRESET )
	{
		const int chosen = static_cast< int >( std::lround( value ) );
		if( chosen != static_cast< int >( std::lround( params[ PT_PRESET ] ) ) )
			applyPreset( chosen );
		return FF_SUCCESS;
	}

	// The host may be restating a value it still believes in rather than the
	// operator moving anything. Letting that through would overwrite the
	// preset's value in params[] AND read as an edit, dropping the dropdown
	// back to Custom -- which is what made presets look like they could not
	// be selected at all. See AGENTS.md.
	if( hostIsRestatingItself( index, value ) )
		return FF_SUCCESS;

	const float previous = params[ index ];
	params[ index ]      = value;

	if( index == PT_SOURCE || index == PT_CHARSET )
		contentDirty = true;

	if( index == PT_FONT && value != previous )
	{
		// The operator moved the dropdown, or a composition set it, so its
		// value wins over the family this instance last drew with -- once. See
		// the note on fontIndexChosen in the header.
		fontIndexChosen = true;
		contentDirty    = true;
	}

	// A slider moved while a preset is active means the operator has taken
	// over: the dropdown falls back to Custom. The equality guard matters —
	// hosts that honour the value events echo the preset's own values straight
	// back through here, and that echo must not un-set the preset.
	const int active = static_cast< int >( std::lround( params[ PT_PRESET ] ) );
	if( active > 0 && std::fabs( value - previous ) > 1e-4f )
	{
		for( unsigned int id : kPresetParamIDs )
		{
			if( id == index )
			{
				// Logged, unlike an ordinary parameter change: this one is a
				// state change an operator can be surprised by, it happens once
				// rather than per frame, and diagnosing vertigo #2 needed a code
				// read precisely because nothing said it had happened.
				diag::info( "preset dropped to Custom: parameter "
				            + std::to_string( index ) + " moved to "
				            + std::to_string( value ) );
				params[ PT_PRESET ] = 0.0f;
				RaiseParamEvent( PT_PRESET, FF_EVENT_FLAG_VALUE );
				break;
			}
		}
	}

	return FF_SUCCESS;
}

const unsigned int* DownpourPlugin::PresetParamIDsForTest( int& count )
{
	count = downpour::presets::kParamCount;
	return kPresetParamIDs;
}

float DownpourPlugin::presetValue( int presetIndex, unsigned int id ) const
{
	if( presetIndex <= 0 || presetIndex > downpour::presets::kCount )
		return -1.0f;

	const downpour::presets::Preset& preset = downpour::presets::kPresets[ presetIndex - 1 ];
	for( int j = 0; j < downpour::presets::kParamCount; ++j )
		if( kPresetParamIDs[ j ] == id )
			return preset.v[ j ];

	return -1.0f;
}

void DownpourPlugin::seedHostValues()
{
	// Seeded on first parameter traffic rather than in the constructor, so the
	// whole mechanism stays in one place. It has to happen BEFORE applyPreset
	// can run: seeding afterwards would record the preset's own values as the
	// host's opening position, and the host's very next restatement would then
	// look like an edit -- which is the bug this exists to fix, reintroduced.
	if( hostValuesSeeded )
		return;

	for( unsigned int i = 0; i < PT_COUNT; ++i )
		hostValues[ i ] = params[ i ];
	hostValuesSeeded = true;
}

bool DownpourPlugin::hostIsRestatingItself( unsigned int index, float value )
{
	const float lastFromHost = hostValues[ index ];
	hostValues[ index ]      = value;

	const float fromPreset =
		presetValue( static_cast< int >( std::lround( params[ PT_PRESET ] ) ), index );
	if( fromPreset < 0.0f )
		return false;

	// A quantisation allowance rather than a float epsilon. A host that keeps
	// its parameters shorter than a float -- or round-trips them through a UI,
	// a MIDI value or a saved composition -- hands back a number near ours
	// rather than ours, and 1e-4 read that as an edit.
	constexpr float kSame = 1e-3f;

	if( std::fabs( value - fromPreset ) <= kSame )
	{
		// The host agreeing with the preset. Nothing to write -- and writing it
		// would actively hurt: a host that quantises hands back a ROUNDED copy
		// of our own value, params[] would take the rounding, and the existing
		// "did a covered parameter move?" test below works to a tighter
		// tolerance than this one and would read that rounding as an edit.
		return true;
	}

	if( std::fabs( value - lastFromHost ) > kSame )
		return false;//neither: the operator has taken over

	// Deliberately not logged. A host that pushes its parameters every frame
	// would put a line here every frame, and a log that scrolls is a log nobody
	// reads. The event worth recording is the one below, in the fallback to
	// Custom, which happens once.
	return true;
}

void DownpourPlugin::applyPreset( int presetIndex )
{
	params[ PT_PRESET ] = static_cast< float >( presetIndex );

	if( presetIndex <= 0 || presetIndex > presets::kCount )
		return;//Custom: the sliders keep whatever they said

	const presets::Preset& preset = presets::kPresets[ presetIndex - 1 ];
	for( int j = 0; j < presets::kParamCount; ++j )
	{
		const unsigned int id = kPresetParamIDs[ j ];
		if( std::fabs( params[ id ] - preset.v[ j ] ) <= 1e-6f )
			continue;

		if( id == PT_SOURCE || id == PT_CHARSET )
			contentDirty = true;

		// The copy is what changes the picture; the event only tells the host
		// to re-read the slider. A host that ignores it renders the preset
		// correctly and merely shows stale knobs.
		params[ id ] = preset.v[ j ];
		RaiseParamEvent( id, FF_EVENT_FLAG_VALUE );
	}
}

float DownpourPlugin::GetFloatParameter( unsigned int index )
{
	return index < PT_COUNT ? params[ index ] : 0.0f;
}

FFResult DownpourPlugin::SetTextParameter( unsigned int index, const char* value )
{
	// Display-only, and it MUST still succeed: instantiateGL pushes every
	// declared default back through the setters on a fresh instance and deletes
	// the instance if one fails, so failing here means no real host can load
	// the plugin -- while every offline harness here carries on passing.
	if( index == PT_ABOUT_TEXT )
		return FF_SUCCESS;

	const std::string incoming = value != nullptr ? value : "";

	std::lock_guard< std::mutex > lock( textMutex );
	switch( index )
	{
	case PT_CUSTOM_TEXT:
		customText   = incoming;
		contentDirty = true;
		return FF_SUCCESS;

	case PT_TEXT_FILE:
		textFilePath = incoming;
		contentDirty = true;
		return FF_SUCCESS;

	case PT_FONT_FILE:
		fontFilePath = incoming;
		contentDirty = true;
		return FF_SUCCESS;

	default:
		return FF_FAIL;
	}
}

char* DownpourPlugin::GetTextParameter( unsigned int index )
{
	if( index == PT_ABOUT_TEXT )
	{
		// Function-local rather than a member: the line is built from
		// compile-time facts, so it is the same for every instance, and the
		// host only needs the pointer to outlive the call. Answered before the
		// lock below -- it shares no state with the text parameters.
		static const std::string aboutLine = stoatworks::about::textParam( 0 );
		return const_cast< char* >( aboutLine.c_str() );
	}

	std::lock_guard< std::mutex > lock( textMutex );

	const std::string* source = nullptr;
	switch( index )
	{
	case PT_CUSTOM_TEXT: source = &customText;   break;
	case PT_TEXT_FILE:   source = &textFilePath; break;
	case PT_FONT_FILE:   source = &fontFilePath; break;
	default:             break;
	}

	textReturn[ 0 ] = '\0';
	if( source != nullptr )
	{
		const size_t length = std::min( source->size(), sizeof( textReturn ) - 1 );
		std::memcpy( textReturn, source->data(), length );
		textReturn[ length ] = '\0';
	}
	return textReturn;
}

//---------------------------------------------------------------------------
// Content
//---------------------------------------------------------------------------
void DownpourPlugin::ResolveTypeface()
{
	std::string wantedFile;
	std::string wantedFamily;
	{
		std::lock_guard< std::mutex > lock( textMutex );
		wantedFile   = fontFilePath;
		wantedFamily = fontFamily;
	}

	// An explicit file beats everything. It is the escape hatch for a font that
	// is not installed, and someone who picked one meant it.
	if( !wantedFile.empty() && typeface.Load( wantedFile, 0 ) )
	{
		std::lock_guard< std::mutex > lock( textMutex );
		fontFamily = typeface.Family();
		return;
	}

	const std::vector< FontFile >& fonts = InstalledFonts();

	// The dropdown holds a family's FontValue, made from its name, and that is
	// what a host saves (Typeface.h). 0 is the built-in face, which is also
	// where a family this machine has not got lands rather than leaving the
	// frame blank. A small value is a position from a composition v1.0.11 or
	// earlier saved, and opens as it did there.
	const auto fromDropdown = [ this ] {
		const long value = std::lround( params[ PT_FONT ] );
		const int found  = FindFontByValue( params[ PT_FONT ] );
		if( value > 0 && value < static_cast< long >( kPositionValues ) )
			diag::info( "the Font list's value " + std::to_string( value )
			            + " is a place in the list, from an older composition; pick the font again to save it by name" );
		else if( found < 0 && value != 0 )
			diag::warn( "the Font list's value " + std::to_string( value ) + " is no font installed here, using the built-in face" );
		return found;
	};

	int chosen = -1;

	if( fontIndexChosen )
	{
		chosen          = fromDropdown();
		fontIndexChosen = false;
	}
	else if( !wantedFamily.empty() )
	{
		// A rebuild for some other reason -- a new Source, a Font File cleared
		// -- keeps the family this instance last drew with. It is never from a
		// composition: no text parameter carries it, so a host never saves it.
		chosen = FindFontByFamily( wantedFamily );
		if( chosen < 0 )
			diag::warn( "font '" + wantedFamily + "' is not installed, using the built-in face" );
	}
	else
	{
		chosen = fromDropdown();
	}

	if( chosen >= 0 && chosen < static_cast< int >( fonts.size() )
	    && typeface.Load( fonts[ chosen ].path, fonts[ chosen ].collectionIndex ) )
	{
		std::lock_guard< std::mutex > lock( textMutex );
		fontFamily = fonts[ chosen ].family;
		return;
	}

	typeface.UseBuiltin();
	std::lock_guard< std::mutex > lock( textMutex );
	fontFamily.clear();
}

void DownpourPlugin::RebuildContent()
{
	std::string text;
	std::string file;
	{
		std::lock_guard< std::mutex > lock( textMutex );
		text = customText;
		file = textFilePath;
	}

	const Source source = static_cast< Source >( OptionFromParam( params[ PT_SOURCE ], static_cast< int >( Source::Count ) ) );
	const CharSet set   = static_cast< CharSet >( OptionFromParam( params[ PT_CHARSET ], static_cast< int >( CharSet::Count ) ) );

	stream = BuildStream( source, set, text, file );

	ResolveTypeface();

	int fromFont = 0, fromBuiltin = 0, missing = 0;
	typeface.BuildAtlas( stream.codepoints, atlasImage, slotForCodepoint, fromFont, fromBuiltin, missing );
	atlasCounts = AtlasCounts { fromFont, fromBuiltin, missing };

	// The stream texture holds atlas slots, not code points. Doing the mapping
	// here rather than in the shader is what lets the shader stay one texelFetch
	// away from a glyph.
	streamSlots.clear();
	streamSlots.reserve( stream.codepoints.size() );
	for( uint32_t codepoint : stream.codepoints )
	{
		const auto found = slotForCodepoint.find( codepoint );
		streamSlots.push_back( static_cast< float >( found == slotForCodepoint.end() ? kBlankSlot : found->second ) );
	}

	if( streamSlots.empty() )
		streamSlots.push_back( static_cast< float >( kBlankSlot ) );

	streamWidth  = std::min( kStreamWidth, static_cast< int >( streamSlots.size() ) );
	streamHeight = ( static_cast< int >( streamSlots.size() ) + streamWidth - 1 ) / streamWidth;
	streamSlots.resize( static_cast< size_t >( streamWidth ) * streamHeight,
	                    static_cast< float >( kBlankSlot ) );

	diag::info( "content rebuilt: " + stream.note + ", " + std::to_string( stream.codepoints.size() )
	            + " codepoints, glyphs " + std::to_string( fromFont ) + " from font / "
	            + std::to_string( fromBuiltin ) + " built-in / " + std::to_string( missing ) + " missing" );

	contentDirty = false;
	uploadDirty  = true;
}

std::string DownpourPlugin::SourceNote() const
{
	std::lock_guard< std::mutex > lock( textMutex );
	std::string note = stream.note;
	if( !fontFamily.empty() )
		note += ", font " + fontFamily;
	else
		note += ", built-in face";
	return note;
}

int DownpourPlugin::SlotForCodepoint( uint32_t codepoint ) const
{
	const auto found = slotForCodepoint.find( codepoint );
	return found == slotForCodepoint.end() ? -1 : found->second;
}

namespace
{
/// The clock the rain runs on, in whatever unit Speed is measured against.
///
/// Free is the host's clock, in seconds. Beat and Bar count beats or bars,
/// recovered statelessly from the tempo and the position-in-bar the host hands
/// us (the same recovery as Orrery and tinsel): the clock estimates how many
/// bars have passed, `barPhase` gives the exact position inside this one, and
/// the whole number reconciling the two is round( estimate - barPhase ) --
/// continuous across the bar line, and exact while the estimate is within half
/// a bar.
///
/// The synced clock's fractional part is raised to a small power, so most of
/// each interval's travel happens at its front: the rain visibly *kicks* on
/// the grid, which is the reason to sync it at all -- advanced evenly, a
/// synced clock just looks like a different Speed. The exponent is a look,
/// not a calibration: 0.3 reads as a kick without the motion ever stopping.
double RainClock( double seconds, float bpm, float barPhase, SyncMode mode )
{
	if( mode == SyncMode::Free )
		return seconds;

	const double tempo      = bpm > 1.0f ? static_cast< double >( bpm ) : 120.0;
	const double barSeconds = 240.0 / tempo;//four beats to the bar
	const double estimate   = seconds / barSeconds;
	const double within     = std::clamp( static_cast< double >( barPhase ), 0.0, 1.0 );

	const double bars  = within + std::round( estimate - within );
	const double count = mode == SyncMode::Beat ? bars * 4.0 : bars;

	double whole      = 0.0;
	const double frac = std::modf( count, &whole );
	return whole + std::pow( frac, 0.3 );
}
} // namespace

void DownpourPlugin::UpdateClock()
{
	// FFGL never says what unit SetTime arrives in, and hosts disagree:
	// Resolume sends MILLISECONDS (measured live at 20.0 per frame at its
	// 50 fps, and the SDK's own Particles sample divides by 1000), while the
	// offline harness sends seconds. Reading it raw is a thousand times fast
	// on the one host that matters and exactly right on the one that gets
	// tested, which is how it stays hidden.
	//
	// This used to guess the unit from the magnitude of a single frame delta
	// and then lock. That had three holes: a delta between 0.5 and 2.0 decided
	// nothing, a burst of sub-0.5 ms frames at load -- a thumbnail render on a
	// quick GPU -- locked it to "seconds" for the rest of the session, and
	// while undecided it assumed seconds, which is precisely the millisecond
	// host's wrong answer.
	//
	// So measure instead of guessing. steady_clock says how much real time
	// passed, the host says how much host time passed, and the ratio names the
	// unit outright. Nothing plausible sits between 1 and 1000, so both bands
	// are wide and a frame fitting neither simply does not vote.
	const double wallNow = wallSeconds();
	if( wallStart < 0.0 )
		wallStart = wallNow;

	// Never read `hostTime` before the host has set it: CFFGLPlugin's
	// constructor initialises bpm and barPhase and leaves hostTime
	// uninitialised, so until SetTime lands it is whatever was in that memory.
	const double raw = hostTimeSeen ? hostTime : -1.0;

	if( clockScale == 0.0 && raw >= 0.0 && lastRawTime >= 0.0 && lastWallTime >= 0.0 )
	{
		const double hostDelta = raw - lastRawTime;
		const double wallDelta = wallNow - lastWallTime;

		// A paused host, a looping clip or a stalled frame tells us nothing.
		if( hostDelta > 0.0 && wallDelta >= 0.0005 )
		{
			const double ratio = hostDelta / wallDelta;
			if( ratio > 0.1 && ratio < 10.0 )
				++secondsVotes;
			else if( ratio > 100.0 && ratio < 10000.0 )
				++millisVotes;

			// Several frames rather than one, so a single odd frame -- the
			// first after a seek, say -- cannot decide it on its own.
			if( secondsVotes >= kClockVotes || millisVotes >= kClockVotes )
			{
				clockScale = millisVotes > secondsVotes ? 0.001 : 1.0;
				diag::info( std::string( "host clock is " )
				            + ( clockScale == 0.001 ? "milliseconds" : "seconds" )
				            + ", scale=" + std::to_string( clockScale ) );
			}
		}
	}

	if( raw >= 0.0 )
		lastRawTime = raw;
	lastWallTime = wallNow;

	// Until the unit is settled -- and for a host that never calls SetTime at
	// all -- run on the real clock. Wrong in origin but right in rate, where
	// assuming seconds would be a thousand times fast on Resolume.
	hostSeconds = ( raw >= 0.0 && clockScale != 0.0 ) ? raw * clockScale : wallNow - wallStart;
}

FFResult DownpourPlugin::SetTime( double time )
{
	hostTimeSeen = true;
	return CFFGLPlugin::SetTime( time );
}

void DownpourPlugin::SetClockScaleForTest( double scale )
{
	clockScale = scale;
}

void DownpourPlugin::TickClockForTest()
{
	UpdateClock();
	UpdateRainAnchor();
}

//---------------------------------------------------------------------------
/// The clock the rain runs on: seconds in Free, a curved bar count otherwise.
double DownpourPlugin::RainSeconds() const
{
	const SyncMode sync = static_cast< SyncMode >( OptionFromParam( params[ PT_SYNC ], static_cast< int >( SyncMode::Count ) ) );
	return RainClock( hostSeconds, bpm, barPhase, sync );
}

/// Whether the anchors apply. Beat and Bar are recovered from the transport
/// each frame and must keep re-locking; only Free is a free-running clock that
/// a control change would otherwise rescale.
bool DownpourPlugin::RainIsFree() const
{
	const SyncMode sync = static_cast< SyncMode >( OptionFromParam( params[ PT_SYNC ], static_cast< int >( SyncMode::Count ) ) );
	return sync == SyncMode::Free;
}

float DownpourPlugin::TravelAt( float speed ) const
{
	const float clock = static_cast< float >( RainSeconds() );
	return RainIsFree() ? travelAnchor + ( clock - anchorClock ) * speed
	                    : clock * speed;
}

float DownpourPlugin::MutateTicksAt( float mutate ) const
{
	const float clock = static_cast< float >( RainSeconds() );
	return RainIsFree() ? mutateAnchor + ( clock - anchorClock ) * mutate
	                    : clock * mutate;
}

//---------------------------------------------------------------------------
void DownpourPlugin::UpdateRainAnchor()
{
	const float clock  = static_cast< float >( RainSeconds() );
	const float speed  = SpeedFromParam( params[ PT_SPEED ] );
	const float mutate = MutateFromParam( params[ PT_MUTATE ] ) * speed / kMutateReferenceSpeed;

	// Beat and Bar are meant to jump -- they re-lock to the transport, which is
	// the point of them. Keep the anchor following the clock while they are
	// selected so that returning to Free resumes rather than leaps.
	if( !RainIsFree() )
	{
		anchorClock  = clock;
		anchorSpeed  = speed;
		anchorMutate = mutate;
		return;
	}

	// First frame: leave the anchors at clock zero at zero. That makes the
	// expressions above identical to the old `clock * speed` and
	// `clock * mutate` for as long as nobody touches either control, which is
	// what keeps every rendered-frame test and tools/sweep.py measuring the same
	// thing they measured before.
	if( anchorSpeed < 0.0f )
	{
		anchorSpeed  = speed;
		anchorMutate = mutate;
		return;
	}

	if( speed != anchorSpeed || mutate != anchorMutate )
	{
		// Both carry together, off the one clock reading. They have to: Mutate
		// is scaled by Speed, so a Speed change moves both, and carrying them at
		// different instants would leave the churn out of step with the rain.
		//
		// Once per change rather than once per frame, so a long session cannot
		// accumulate rounding into a drift, and the frame rate still cannot move
		// a drop.
		travelAnchor += ( clock - anchorClock ) * anchorSpeed;
		mutateAnchor += ( clock - anchorClock ) * anchorMutate;
		anchorClock  = clock;
		anchorSpeed  = speed;
		anchorMutate = mutate;
	}
}

float DownpourPlugin::TravelForTest() const
{
	return TravelAt( SpeedFromParam( params[ PT_SPEED ] ) );
}

float DownpourPlugin::MutateTicksForTest() const
{
	const float speed = SpeedFromParam( params[ PT_SPEED ] );
	return MutateTicksAt( MutateFromParam( params[ PT_MUTATE ] ) * speed / kMutateReferenceSpeed );
}

double DownpourPlugin::ClockScaleForTest() const
{
	return clockScale;
}

double DownpourPlugin::HostSecondsForTest() const
{
	return hostSeconds;
}

void DownpourPlugin::UpdateAudio()
{
	const ParamInfo* info = FindParamInfo( PT_AUDIO );
	if( info == nullptr )
		return;

	// Frame delta for the release filter, off the normalised clock UpdateClock
	// just advanced, so the ms-vs-seconds question is already settled. First
	// frame -- or a clock that has not moved -- snaps instead.
	const double now = hostSeconds;
	const double dt  = ( audioClock >= 0.0 && now > audioClock ) ? now - audioClock : 0.0;
	audioClock       = now;

	// Fast up, slow down: a flare that arrives a frame late reads as broken,
	// while one that takes ~150 ms to die away reads as intended.
	const float release = dt > 0.0 ? 1.0f - std::exp( static_cast< float >( -dt / 0.15 ) ) : 1.0f;

	const size_t bins = std::min( info->elements.size(), audioLevel.size() );
	for( size_t i = 0; i < bins; ++i )
	{
		// sqrt because bin magnitudes bunch near zero: a spectrum used raw
		// lights nothing but the kick drum's columns.
		const float raw = std::sqrt( std::max( 0.0f, info->elements[ i ].value ) );

		if( raw >= audioLevel[ i ] )
			audioLevel[ i ] = raw;
		else
			audioLevel[ i ] += ( raw - audioLevel[ i ] ) * release;
	}
}

RainState DownpourPlugin::CurrentState( int width, int height ) const
{
	const SyncMode sync = static_cast< SyncMode >( OptionFromParam( params[ PT_SYNC ], static_cast< int >( SyncMode::Count ) ) );

	RainState state;
	state.audioLevel = params[ PT_AUDIO_LEVEL ];
	state.audio      = audioLevel;
	state.columns   = ColumnsFromParam( params[ PT_COLUMNS ] );
	state.rows      = RowsForAspect( state.columns, width, height );
	state.speed     = SpeedFromParam( params[ PT_SPEED ] );
	state.trail     = TrailFromParam( params[ PT_TRAIL ] );
	state.density   = params[ PT_DENSITY ];
	// Scaled by Speed so churn calms with the rain — see kMutateReferenceSpeed.
	state.mutate    = MutateFromParam( params[ PT_MUTATE ] ) * state.speed / kMutateReferenceSpeed;

	// Positions rather than clock products: see UpdateRainAnchor. Until the
	// operator has moved Speed or Mutate these are exactly `clock * speed` and
	// `clock * mutate`, because both anchors start at clock zero at zero.
	state.travel      = TravelAt( state.speed );
	state.mutateTicks = MutateTicksAt( state.mutate );
	state.falloff   = FalloffFromParam( params[ PT_FALLOFF ] );
	state.seed      = SeedFromParam( params[ PT_SEED ] );
	state.direction = static_cast< Direction >( OptionFromParam( params[ PT_DIRECTION ], static_cast< int >( Direction::Count ) ) );
	state.flow      = stream.flow;
	state.streamLength = std::max( 1, static_cast< int >( stream.codepoints.size() ) );
	return state;
}

//---------------------------------------------------------------------------
// GL
//---------------------------------------------------------------------------
bool DownpourPlugin::UploadAtlas()
{
	if( atlasImage.size() < static_cast< size_t >( kAtlasPx ) * kAtlasPx )
		return false;

	if( atlasTexture == 0 )
		glGenTextures( 1, &atlasTexture );

	glBindTexture( GL_TEXTURE_2D, atlasTexture );
	glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_R8, kAtlasPx, kAtlasPx, 0, GL_RED, GL_UNSIGNED_BYTE,
	              atlasImage.data() );

	// Mipmapped and linear. A cell can be four pixels across or four hundred
	// depending on the column count and the output size, and a hardware box
	// filter gets the average right at any ratio for one fetch.
	glGenerateMipmap( GL_TEXTURE_2D );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	glBindTexture( GL_TEXTURE_2D, 0 );

	return true;
}

bool DownpourPlugin::UploadStream()
{
	if( streamSlots.empty() || streamWidth <= 0 || streamHeight <= 0 )
		return false;

	if( streamTexture == 0 )
		glGenTextures( 1, &streamTexture );

	glBindTexture( GL_TEXTURE_2D, streamTexture );
	glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_R32F, streamWidth, streamHeight, 0, GL_RED, GL_FLOAT,
	              streamSlots.data() );

	// GL_NEAREST and no mipmaps, and it is read with texelFetch anyway. These
	// values are slot numbers, not quantities: interpolate two of them and you
	// address a third glyph that neither cell asked for.
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	glBindTexture( GL_TEXTURE_2D, 0 );

	return true;
}

FFResult DownpourPlugin::InitGL( const FFGLViewportStruct* vp )
{
	diag::init();
	diag::info( std::string( "InitGL, GL " )
	            + reinterpret_cast< const char* >( glGetString( GL_VERSION ) != nullptr ? glGetString( GL_VERSION ) : reinterpret_cast< const GLubyte* >( "unknown" ) ) );

	// One shader, compiled with or without the input path. A shader that will
	// not compile is the failure that actually happens, and from the operator's
	// side it looks like "the plugin does nothing" with no message anywhere --
	// which is what Diag is for.
	std::string fragment = kRainShader;
	{
		// After the #version line, which must be first in a GLSL source.
		const size_t afterVersion = fragment.find( '\n' );
		if( afterVersion != std::string::npos )
		{
			std::string defines;
			if( overInput )
				defines += kEffectDefine;
			if( cellDebug )
				defines += kCellDebugDefine;
			fragment.insert( afterVersion + 1, defines );
		}
	}

	if( !shader.Compile( kVertexShader, fragment.c_str() ) )
	{
		diag::error( "rain shader would not compile" );
		DeInitGL();
		return FF_FAIL;
	}

	if( !quad.Initialise() )
	{
		diag::error( "screen quad would not initialise" );
		DeInitGL();
		return FF_FAIL;
	}

	contentDirty = true;
	return CFFGLPlugin::InitGL( vp );
}

void DownpourPlugin::Render( int width, int height, GLuint inputTexture, float maxU, float maxV )
{
	if( contentDirty )
		RebuildContent();

	if( uploadDirty )
	{
		UploadAtlas();
		UploadStream();
		uploadDirty = false;
	}

	UpdateClock();
	UpdateRainAnchor();
	UpdateAudio();

	const RainState state = CurrentState( width, height );

	ffglex::ScopedShaderBinding shaderBinding( shader.GetGLID() );

	glActiveTexture( GL_TEXTURE0 );
	glBindTexture( GL_TEXTURE_2D, atlasTexture );
	glActiveTexture( GL_TEXTURE1 );
	glBindTexture( GL_TEXTURE_2D, streamTexture );

	shader.Set( "AtlasTexture", 0 );
	shader.Set( "StreamTexture", 1 );

	shader.Set( "Travel", state.travel );
	shader.Set( "MutateTicks", state.mutateTicks );
	shader.Set( "Grid", static_cast< float >( state.columns ), static_cast< float >( state.rows ) );
	shader.Set( "Trail", state.trail );
	shader.Set( "Density", state.density );
	shader.Set( "Mutate", state.mutate );
	shader.Set( "Falloff", state.falloff );
	shader.Set( "DirectionMode", static_cast< int >( state.direction ) );
	shader.Set( "FlowMode", static_cast< int >( state.flow ) );
	shader.Set( "StreamLength", state.streamLength );
	shader.Set( "StreamSize", static_cast< float >( streamWidth ), static_cast< float >( streamHeight ) );
	shader.Set( "Resolution", static_cast< float >( width ), static_cast< float >( height ) );

	// Seed is a uint in the shader; FFGLShader has no uint setter, so it goes
	// through the raw uniform. A mismatch here is silent -- glUniform on -1 is
	// a documented no-op -- which is what tools/sweep.py exists to catch.
	glUniform1ui( glGetUniformLocation( shader.GetGLID(), "Seed" ), state.seed );

	// The spectrum too: FFGLShader has no array setter.
	shader.Set( "AudioLevel", state.audioLevel );
	glUniform1fv( glGetUniformLocation( shader.GetGLID(), "Audio" ), kAudioBins, state.audio.data() );

	shader.Set( "AtlasLayout", static_cast< float >( kAtlasCols ), static_cast< float >( kAtlasRows ) );
	shader.Set( "AtlasSize", static_cast< float >( kAtlasPx ), static_cast< float >( kAtlasPx ) );
	shader.Set( "AtlasMetrics", static_cast< float >( kSlotPx ), static_cast< float >( kGlyphPx ),
	            static_cast< float >( kBorderPx ) );
	shader.Set( "GlyphScale", GlyphScaleFromParam( params[ PT_GLYPH_SCALE ] ) );
	shader.Set( "MirrorGlyphs", params[ PT_MIRROR ] >= 0.5f ? 1.0f : 0.0f );

	shader.Set( "TextColour", params[ PT_TEXT_R ], params[ PT_TEXT_G ], params[ PT_TEXT_B ] );
	shader.Set( "TextOpacity", params[ PT_TEXT_OPACITY ] );
	shader.Set( "HeadColour", params[ PT_HEAD_R ], params[ PT_HEAD_G ], params[ PT_HEAD_B ] );
	shader.Set( "HeadBoost", HeadBoostFromParam( params[ PT_HEAD_BOOST ] ) );
	shader.Set( "BackColour", params[ PT_BACK_R ], params[ PT_BACK_G ], params[ PT_BACK_B ] );
	shader.Set( "BackOpacity", params[ PT_BACK_OPACITY ] );
	shader.Set( "Glow", GlowFromParam( params[ PT_GLOW ] ) );

	if( overInput )
	{
		glActiveTexture( GL_TEXTURE2 );
		glBindTexture( GL_TEXTURE_2D, inputTexture );
		shader.Set( "InputTexture", 2 );
		shader.Set( "MaxUV", maxU, maxV );
		shader.Set( "Mix_", params[ PT_MIX ] );
	}

	quad.Draw();

	glActiveTexture( GL_TEXTURE2 );
	glBindTexture( GL_TEXTURE_2D, 0 );
	glActiveTexture( GL_TEXTURE1 );
	glBindTexture( GL_TEXTURE_2D, 0 );
	glActiveTexture( GL_TEXTURE0 );
	glBindTexture( GL_TEXTURE_2D, 0 );
}

FFResult DownpourPlugin::ProcessOpenGL( ProcessOpenGLStruct* pGL )
{
	int width  = 0;
	int height = 0;
	GLuint inputTexture = 0;
	float maxU = 1.0f;
	float maxV = 1.0f;

	if( overInput )
	{
		if( pGL == nullptr || pGL->numInputTextures < 1 || pGL->inputTextures[ 0 ] == nullptr )
			return FF_FAIL;

		const FFGLTextureStruct& texture = *pGL->inputTextures[ 0 ];
		inputTexture = texture.Handle;
		width        = texture.Width;
		height       = texture.Height;

		// The input texture can be bigger than the picture; MaxUV is the
		// fraction that was really drawn. The rain itself is drawn in frame
		// space and never touches this -- only the fetch of the clip does.
		const FFGLTexCoords coords = GetMaxGLTexCoords( texture );
		maxU = coords.s;
		maxV = coords.t;
	}
	else
	{
		width  = static_cast< int >( currentViewport.width );
		height = static_cast< int >( currentViewport.height );
	}

	if( width <= 0 || height <= 0 )
		return FF_FAIL;

	Render( width, height, inputTexture, maxU, maxV );
	return FF_SUCCESS;
}

FFResult DownpourPlugin::DeInitGL()
{
	shader.FreeGLResources();
	quad.Release();

	if( atlasTexture != 0 )
	{
		glDeleteTextures( 1, &atlasTexture );
		atlasTexture = 0;
	}
	if( streamTexture != 0 )
	{
		glDeleteTextures( 1, &streamTexture );
		streamTexture = 0;
	}

	uploadDirty = true;
	return FF_SUCCESS;
}

} // namespace downpour
