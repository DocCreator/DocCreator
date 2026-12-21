"""Tests of the python bindings of the degradation library.

The bindings had no test at all: every degradation is reached from python
through the ndarray converter, which has to decide, for an arbitrary numpy
array, whether it can be seen as an image and with which type. The cases
that matter are the ones a user hits by accident -- a float or a 16 bit
array, two channels, no pixel at all, more than three dimensions, a
non-contiguous slice -- and each of them has to be refused with an
exception rather than reinterpreted.

The seeded degradations are also checked end to end: the seed is the only
way a generated corpus can be reproduced, and it crosses the binding.
"""

import pathlib

import numpy as np
import pytest

import DocCreatorPy as dc


ROWS, COLS = 60, 80

#the data of the repository: stain images, phantom patterns, meshes
DATA = pathlib.Path(__file__).resolve().parents[2] / "data"
STAINS = str(DATA / "Image" / "stainImages" / "images")
PHANTOM_PATTERNS = str(DATA / "Image" / "phantomPatterns")
MESH = str(DATA / "Mesh" / "PlaneRegular.brs")

SEED_A = 42
SEED_B = 43


def make_image(channels=None, dtype=np.uint8):
    """An image with two dark blocks on a light background."""
    shape = (ROWS, COLS) if channels is None else (ROWS, COLS, channels)
    img = np.full(shape, 210, dtype=dtype)
    img[10:30, 10:25] = 40
    img[10:30, 40:55] = 40
    return img


def make_pattern():
    """A CV_8UC1 hole/stain pattern: a white disc on black."""
    side = 30
    pattern = np.zeros((side, side), dtype=np.uint8)
    y, x = np.ogrid[:side, :side]
    pattern[(y - side // 2) ** 2 + (x - side // 2) ** 2 <= (side // 3) ** 2] = 255
    return pattern


#every shape the bindings document as accepted
GOOD_SHAPES = [None, 1, 3, 4]

#(description, array) pairs that must all be refused
def bad_images():
    return [
        ("uint16", make_image(dtype=np.uint16)),
        #210 does not fit in an int8: numpy 2 refuses it in np.full()
        ("int8", make_image().astype(np.int8)),
        ("float32", make_image(dtype=np.float32)),
        ("float64", make_image(dtype=np.float64)),
        ("bool", np.zeros((ROWS, COLS), dtype=bool)),
        ("two channels", make_image(channels=2)),
        ("five channels", make_image(channels=5)),
        ("empty", np.zeros((0, 0), dtype=np.uint8)),
        ("one dimension", np.zeros((ROWS,), dtype=np.uint8)),
        ("no dimension", np.uint8(7)),
        ("four dimensions", np.zeros((2, ROWS, COLS, 2), dtype=np.uint8)),
        ("not an array", [[1, 2], [3, 4]]),
        ("none", None),
    ]


def call_with(img, name):
    """Call the degradation @a name on @a img with otherwise valid arguments."""
    calls = {
        "characterDegradation": lambda i: dc.characterDegradation(i, 5, .33, .33, SEED_A),
        "addGaussianNoise": lambda i: dc.addGaussianNoise(i, 0., 20., dc.AddNoiseType.AS_IS, SEED_A),
        "addSpeckleNoise": lambda i: dc.addSpeckleNoise(i, 0., .5, dc.AddNoiseType.AS_IS, SEED_A),
        "addSaltAndPepperNoise": lambda i: dc.addSaltAndPepperNoise(i, .15, .5, SEED_A),
        "blur": lambda i: dc.blur(i, dc.BlurMethod.GAUSSIAN, 3),
        "elasticTransform": lambda i: dc.elasticTransform(i, 20., .08, dc.ElasticBorderReplication.BLACK, dc.ElasticInterpolation.BILINEAR, SEED_A),
        "elasticTransform2": lambda i: dc.elasticTransform2(i, 20., .08, 9., dc.ElasticBorderReplication.BLACK, dc.ElasticInterpolation.BILINEAR, SEED_A),
        "rotateFillColor": lambda i: dc.rotateFillColor(i, 5., (0., 0., 0., 255.)),
        "rotateFillBorder": lambda i: dc.rotateFillBorder(i, 5., dc.RotationBorderReplication.WRAP),
        "rotateFillInpaint1": lambda i: dc.rotateFillInpaint1(i, 5., .05),
        "shadowBinding": lambda i: dc.shadowBinding(i, dc.ShadowBorder.TOP, 10, .5, 45.),
        "shadowBinding2": lambda i: dc.shadowBinding2(i, .2, dc.ShadowBorder.TOP, .5, 45.),
        "addHoleAtRandom": lambda i: dc.addHoleAtRandom(i, make_pattern(), 0, dc.HoleType.CENTER, 0., dc.HoleSide.BORDER_TOP, (0., 0., 0., 255.), None, 0, .1, SEED_A),
    }
    return calls[name](img)


#the degradations above, which all take one image and give one back
ONE_IMAGE_DEGRADATIONS = [
    "characterDegradation",
    "addGaussianNoise",
    "addSpeckleNoise",
    "addSaltAndPepperNoise",
    "blur",
    "elasticTransform",
    "elasticTransform2",
    "rotateFillColor",
    "rotateFillBorder",
    "rotateFillInpaint1",
    "shadowBinding",
    "shadowBinding2",
    "addHoleAtRandom",
]

#those of them that take a seed
SEEDED_DEGRADATIONS = [
    "characterDegradation",
    "addGaussianNoise",
    "addSpeckleNoise",
    "addSaltAndPepperNoise",
    "elasticTransform",
    "elasticTransform2",
    "addHoleAtRandom",
]


@pytest.mark.parametrize("name", ONE_IMAGE_DEGRADATIONS)
@pytest.mark.parametrize("channels", GOOD_SHAPES)
def test_accepts_every_documented_shape(name, channels):
    img = make_image(channels)
    before = img.copy()

    out = call_with(img, name)

    assert isinstance(out, np.ndarray)
    assert out.dtype == np.uint8
    #a single channel image comes back without its channel axis: there is
    #no such thing as a one channel cv::Mat with three dimensions
    expected = (ROWS, COLS) if channels in (None, 1) else img.shape
    assert out.shape == expected
    #the input is never modified in place
    assert np.array_equal(img, before)


@pytest.mark.parametrize("name", ONE_IMAGE_DEGRADATIONS)
@pytest.mark.parametrize("channels", GOOD_SHAPES)
def test_changes_the_image(name, channels):
    #B: only the type and the shape were checked, which a degradation that
    # gives back a copy of its image passes (as the shadow binding with
    # its distance unchecked, and the blur estimate, went unnoticed)
    img = make_image(channels)
    out = call_with(img, name)
    assert not np.array_equal(out, img.reshape(out.shape))


@pytest.mark.parametrize("name", ONE_IMAGE_DEGRADATIONS)
@pytest.mark.parametrize("description,img", bad_images(),
                         ids=[d for d, _ in bad_images()])
def test_refuses_what_is_not_an_image(name, description, img):
    with pytest.raises((ValueError, TypeError)):
        call_with(img, name)


@pytest.mark.parametrize("description,value", [
    ("int", 3),
    ("float", 2.5),
    ("tuple", (1., 2., 3.)),
    ("int too large for a long", 2**70),
    ("list", [[1, 2], [3, 4]]),
], ids=lambda v: v if isinstance(v, str) else "")
def test_says_that_it_is_not_an_array(description, value):
    #B: ints, floats and tuples were converted to a column of doubles, that
    # the degradation refused, or not; 2**70 left an OverflowError pending.
    # And pybind11 replaced the converter's message by its own
    with pytest.raises(TypeError, match="not a numpy array"):
        dc.blur(value, dc.BlurMethod.GAUSSIAN, 3)


@pytest.mark.parametrize("description,img,reason", [
    ("bool", np.zeros((ROWS, COLS), dtype=bool), "data type"),
    ("one dimension", np.zeros((ROWS,), dtype=np.uint8), "fewer than 2 dimensions"),
], ids=lambda v: v if isinstance(v, str) else "")
def test_says_why_an_array_is_refused(description, img, reason):
    with pytest.raises(TypeError, match=reason):
        dc.blur(img, dc.BlurMethod.GAUSSIAN, 3)


@pytest.mark.parametrize("name", ONE_IMAGE_DEGRADATIONS)
def test_accepts_a_non_contiguous_view(name):
    #a slice of a larger array has a row stride that is not its width
    whole = make_image(3)
    view = whole[:, ::2]
    assert not view.flags["C_CONTIGUOUS"]

    out = call_with(view, name)
    assert out.shape == view.shape
    assert out.dtype == np.uint8


@pytest.mark.parametrize("name", SEEDED_DEGRADATIONS)
def test_the_seed_crosses_the_binding(name):
    img = make_image(3)

    first = call_with(img, name)
    again = call_with(img, name)
    assert np.array_equal(first, again)

    #and a different seed gives something else
    def with_seed_b(i):
        return {
            "characterDegradation": lambda: dc.characterDegradation(i, 5, .33, .33, SEED_B),
            "addGaussianNoise": lambda: dc.addGaussianNoise(i, 0., 20., dc.AddNoiseType.AS_IS, SEED_B),
            "addSpeckleNoise": lambda: dc.addSpeckleNoise(i, 0., .5, dc.AddNoiseType.AS_IS, SEED_B),
            "addSaltAndPepperNoise": lambda: dc.addSaltAndPepperNoise(i, .15, .5, SEED_B),
            "elasticTransform": lambda: dc.elasticTransform(i, 20., .08, dc.ElasticBorderReplication.BLACK, dc.ElasticInterpolation.BILINEAR, SEED_B),
            "elasticTransform2": lambda: dc.elasticTransform2(i, 20., .08, 9., dc.ElasticBorderReplication.BLACK, dc.ElasticInterpolation.BILINEAR, SEED_B),
            "addHoleAtRandom": lambda: dc.addHoleAtRandom(i, make_pattern(), 0, dc.HoleType.CENTER, 0., dc.HoleSide.BORDER_TOP, (0., 0., 0., 255.), None, 0, .1, SEED_B),
        }[name]()

    other = with_seed_b(img)
    assert not np.array_equal(first, other)


def test_the_defaults_of_the_cpp_api():
    #B: rotateFillInpaint2/3 documented backgroundImg as optional, None,
    # and required it; gddDegradation and characterDegradation did not
    # give the defaults of the C++ API
    img = make_image(3)
    assert dc.rotateFillInpaint2(img, 5.).shape == img.shape
    assert dc.rotateFillInpaint3(img, 5.).shape == img.shape
    assert dc.characterDegradation(img).shape == img.shape
    assert np.array_equal(dc.characterDegradation(img, seed=SEED_A),
                          dc.characterDegradation(img, 1, .33, .33, SEED_A))
    assert np.array_equal(dc.gddDegradation(img, STAINS, seed=SEED_A),
                          dc.gddDegradation(img, STAINS, 20, seed=SEED_A))


def test_a_hole_side_prints_both_its_names():
    #B: a border and a corner share each value, and a corner printed as
    # the border of its value
    assert str(dc.HoleSide.CORNER_TOPRIGHT) == "HoleSide.BORDER_RIGHT/CORNER_TOPRIGHT"
    assert repr(dc.HoleSide.CORNER_BOTTOMLEFT) == "<HoleSide.BORDER_LEFT/CORNER_BOTTOMLEFT: 3>"
    assert dc.HoleSide.BORDER_TOP == dc.HoleSide.CORNER_TOPLEFT


def test_no_seed_is_accepted():
    #the seed is optional, and None means a non reproducible one
    img = make_image(3)
    assert dc.characterDegradation(img, 5, .33, .33).shape == img.shape
    assert dc.characterDegradation(img, 5, .33, .33, None).shape == img.shape


class TestPositionTuples:
    """The tuple arguments go through their own converters."""

    def test_bleed_through_takes_a_position(self):
        recto = make_image(3)
        verso = make_image(3)[:, ::-1].copy()
        out = dc.bleedThrough(recto, verso, 5, (0, 0), 1)
        assert out.shape == recto.shape

    @pytest.mark.parametrize("pos", [(), (1,), (1, 2, 3), "xy", 3, None,
                                     (1.5, "a")])
    def test_bleed_through_refuses_a_bad_position(self, pos):
        recto = make_image(3)
        verso = make_image(3)
        with pytest.raises((ValueError, TypeError)):
            dc.bleedThrough(recto, verso, 5, pos, 1)

    def test_add_hole_takes_a_position_and_a_colour(self):
        img = make_image(3)
        out = dc.addHole(img, make_pattern(), (10, 10), 0,
                         dc.HoleType.CENTER, dc.HoleSide.BORDER_TOP,
                         (0., 0., 0., 255.))
        assert out.shape == img.shape

    @pytest.mark.parametrize("color", [(1.,), (1., 2.), (1., 2., 3.),
                                       (1., 2., 3., 4.)])
    def test_add_hole_takes_a_colour_of_one_to_four_components(self, color):
        #a cv::Scalar is one to four doubles, the missing ones being zero
        img = make_image(3)
        out = dc.addHole(img, make_pattern(), (10, 10), 0,
                         dc.HoleType.CENTER, dc.HoleSide.BORDER_TOP, color)
        assert out.shape == img.shape

    @pytest.mark.parametrize("color", [(), (1., 2., 3., 4., 5.),
                                       "rgba", None, (1., "a", 3., 4.)])
    def test_add_hole_refuses_a_bad_colour(self, color):
        img = make_image(3)
        with pytest.raises((ValueError, TypeError)):
            dc.addHole(img, make_pattern(), (10, 10), 0,
                       dc.HoleType.CENTER, dc.HoleSide.BORDER_TOP, color)


class TestTwoImageDegradations:
    """The degradations that take a second image check it too."""

    def test_bleed_through_refuses_a_verso_of_another_type(self):
        recto = make_image(3)
        verso = make_image(1)
        with pytest.raises((ValueError, TypeError)):
            dc.bleedThrough(recto, verso, 5, (0, 0), 1)

    def test_rotate_fill_image_refuses_a_background_of_another_type(self):
        img = make_image(3)
        background = make_image(dtype=np.uint16)
        with pytest.raises((ValueError, TypeError)):
            dc.rotateFillImage(img, 5., background)

    def test_add_hole_refuses_a_pattern_that_is_not_an_image(self):
        img = make_image(3)
        with pytest.raises((ValueError, TypeError)):
            dc.addHole(img, np.zeros((0, 0), dtype=np.uint8), (10, 10), 0,
                       dc.HoleType.CENTER, dc.HoleSide.BORDER_TOP,
                       (0., 0., 0., 255.))


class TestOutOfRangeValues:
    """Out-of-range parameters are refused, not clamped silently."""

    @pytest.mark.parametrize("ratios", [(-.1, .5), (.5, -.1), (1.1, 0.),
                                        (.6, .6)])
    def test_character_degradation_ratios(self, ratios):
        img = make_image(3)
        with pytest.raises((ValueError, TypeError)):
            dc.characterDegradation(img, 5, ratios[0], ratios[1], SEED_A)

    @pytest.mark.parametrize("border,distance", [
        ("TOP", ROWS + 1), ("BOTTOM", ROWS + 1), ("LEFT", COLS + 1),
        ("RIGHT", COLS + 1), ("TOP", -1), ("RIGHT", -1)])
    def test_shadow_binding_distance(self, border, distance):
        #a distance larger than the image wrote out of it
        img = make_image(3)
        with pytest.raises((ValueError, TypeError)):
            dc.shadowBinding(img, getattr(dc.ShadowBorder, border), distance, .5, 45.)

    @pytest.mark.parametrize("params", [(-.1, .5, 45.), (1.1, .5, 45.),
                                        (.2, -.1, 45.), (.2, 1.1, 45.),
                                        (.2, .5, -1.), (.2, .5, 91.)])
    def test_shadow_binding2_ratio_intensity_angle(self, params):
        img = make_image(3)
        ratio, intensity, angle = params
        with pytest.raises((ValueError, TypeError)):
            dc.shadowBinding2(img, ratio, dc.ShadowBorder.TOP, intensity, angle)

    @pytest.mark.parametrize("amount", [-.1, 1.1])
    def test_salt_and_pepper_amount(self, amount):
        img = make_image(3)
        with pytest.raises((ValueError, TypeError)):
            dc.addSaltAndPepperNoise(img, amount, .5, SEED_A)


def expected_shape(img):
    """A single channel image comes back without its channel axis, cf
    test_accepts_every_documented_shape."""
    return img.shape[:2] if img.ndim == 3 and img.shape[2] == 1 else img.shape


class TestTheOtherDegradations:
    """The bindings the tests above do not reach: those that read data from
    a directory or a file, and those that take a background image."""

    @pytest.mark.parametrize("channels", GOOD_SHAPES)
    def test_gdd_copy_onto(self, channels):
        #copyOnto() threw on every 4-channel image
        img = make_image(channels)
        if channels == 4:
            img[..., 3] = np.arange(ROWS, dtype=np.uint8)[:, None] + 100
        before = img.copy()
        stain = np.full((20, 20, 3), 255, dtype=np.uint8)
        for x in range(0, 20, 4):
            stain[:, x:x + 2] = 0
        out = dc.gddCopyOnto(img, stain, (COLS // 2, ROWS // 2))
        assert out.shape == expected_shape(img) and out.dtype == img.dtype
        assert np.array_equal(img, before)
        assert not np.array_equal(out, img.reshape(out.shape))
        if channels == 4:
            #the alpha channel of img is kept
            assert np.array_equal(out[..., 3], img[..., 3])

    @pytest.mark.parametrize("channels", GOOD_SHAPES)
    def test_gdd_degradation(self, channels):
        img = make_image(channels)
        before = img.copy()
        a = dc.gddDegradation(img, STAINS, 3, dc.GDDInsertion.GDD_INSERT_AS_IS, True, SEED_A)
        assert a.shape == expected_shape(img) and a.dtype == img.dtype
        assert np.array_equal(img, before)
        assert not np.array_equal(a, img.reshape(a.shape))
        #the seed crosses the binding
        assert np.array_equal(a, dc.gddDegradation(img, STAINS, 3, dc.GDDInsertion.GDD_INSERT_AS_IS, True, SEED_A))

    @pytest.mark.parametrize("insert", list(dc.GDDInsertion.__members__.values()))
    def test_gdd_degradation_insertion_types(self, insert):
        img = make_image(3)
        out = dc.gddDegradation(img, STAINS, 2, insert, False, SEED_A)
        assert out.shape == img.shape

    def test_gdd_degradation_of_no_stain_is_the_image(self):
        img = make_image(3)
        assert np.array_equal(dc.gddDegradation(img, STAINS, 0, seed=SEED_A), img)

    def test_gdd_degradation_with_no_stain_directory_is_the_image(self):
        img = make_image(3)
        assert np.array_equal(dc.gddDegradation(img, "/nonexistent", 3, seed=SEED_A), img)

    def test_gdd_copy_onto(self):
        img = make_image(3)
        stain = np.full((20, 20, 3), 90, dtype=np.uint8)
        stain[5:15, 5:15] = 10
        before = img.copy()
        inside = dc.gddCopyOnto(img, stain, (COLS // 2, ROWS // 2))
        assert inside.shape == img.shape
        assert np.array_equal(img, before)
        assert not np.array_equal(inside, img)
        #a stain wholly outside the image leaves it as it is
        assert np.array_equal(dc.gddCopyOnto(img, stain, (10 * COLS, 10 * ROWS)), img)

    @pytest.mark.parametrize("channels", GOOD_SHAPES)
    def test_phantom_character(self, channels):
        img = make_image(channels)
        before = img.copy()
        a = dc.phantomCharacter(img, .9, PHANTOM_PATTERNS, SEED_A)
        assert a.shape == expected_shape(img) and a.dtype == img.dtype
        assert np.array_equal(img, before)
        assert np.array_equal(a, dc.phantomCharacter(img, .9, PHANTOM_PATTERNS, SEED_A))

    def test_phantom_character_takes_its_path_by_keyword(self):
        #the probability has a default but comes before the path, which
        # has none: the default is reachable by keyword only
        img = make_image(3)
        out = dc.phantomCharacter(img, phantomPatternsPath=PHANTOM_PATTERNS, seed=SEED_A)
        assert out.shape == img.shape

    def test_phantom_character_of_probability_zero_is_the_image(self):
        img = make_image(3)
        assert np.array_equal(dc.phantomCharacter(img, 0., PHANTOM_PATTERNS, SEED_A), img)

    @pytest.mark.parametrize("name", ["rotateFillImage", "rotateFillInpaint2", "rotateFillInpaint3"])
    @pytest.mark.parametrize("channels", GOOD_SHAPES)
    def test_rotations_with_a_background(self, name, channels):
        img = make_image(channels)
        background = np.full_like(img, 120)
        before = img.copy()
        out = getattr(dc, name)(img, 10., background)
        assert out.shape == expected_shape(img) and out.dtype == img.dtype
        assert np.array_equal(img, before)
        assert not np.array_equal(out, img.reshape(out.shape))
        #the dark blocks of the image are kept: rotateFillInpaint3 once
        # gave the rotated background alone, of the value 120 everywhere
        assert out[..., :3].min() < 100 if out.ndim == 3 else out.min() < 100

    def test_rotate_fill_image_n(self):
        img = make_image(3)
        background = np.full_like(img, 120)
        out = dc.rotateFillImageN(img, 10., background, 2)
        assert out.shape == img.shape
        assert not np.array_equal(out, img)

    def test_degrade_3d_keeps_the_shape(self):
        #without OSMesa, the 3D degradation gives the image back as it is
        img = make_image(3)
        before = img.copy()
        out = dc.degrade3D(img, MESH, True, SEED_A)
        assert out.shape == img.shape and out.dtype == img.dtype
        assert np.array_equal(img, before)
        background = np.full((ROWS + 10, COLS + 10, 3), 120, dtype=np.uint8)
        out = dc.degrade3DWithBackground(img, MESH, background, True, SEED_A)
        assert out.shape == img.shape

    @pytest.mark.parametrize("mesh", ["no_such_mesh.brs",
                                      str(DATA / "Mesh" / "verticalColorBands.png")])
    def test_degrade_3d_a_mesh_not_loaded_is_never_none(self, mesh):
        #a mesh that could not be loaded gave an empty image, which the
        #module returned as None: the caller failed later, on None.shape.
        #With OSMesa, it raises; without, the image is given back.
        img = make_image(3)
        background = np.full((ROWS + 10, COLS + 10, 3), 120, dtype=np.uint8)
        with_osmesa = not np.array_equal(dc.degrade3D(img, MESH, False, SEED_A), img)
        calls = [lambda: dc.degrade3D(img, mesh, True, SEED_A),
                 lambda: dc.degrade3DWithBackground(img, mesh, background, True, SEED_A)]
        for call in calls:
            if with_osmesa:
                with pytest.raises(ValueError):
                    call()
            else:
                out = call()
                assert out is not None and out.shape == img.shape


class TestWhatTheConverterIsGiven:
    """The ndarray converter also takes python numbers and tuples, which it
    turns into a column of doubles, and copies the arrays whose layout a
    cv::Mat cannot have. Neither is an image; the copies must give the image
    the array holds."""

    @pytest.mark.parametrize("value", [7, 7.5, (1, 2), (1, "a"),
                                       np.zeros((ROWS, COLS), dtype=np.int64)])
    def test_refuses_numbers_tuples_and_64_bit_integers(self, value):
        with pytest.raises((ValueError, TypeError)):
            dc.blur(value, dc.BlurMethod.GAUSSIAN, 3)

    @pytest.mark.parametrize("view", ["transposed", "flipped rows", "flipped columns", "every other row"])
    @pytest.mark.parametrize("channels", [None, 3])
    def test_a_copied_layout_gives_the_same_image(self, view, channels):
        base = make_image(channels)
        base = (base.astype(np.int32) + np.arange(base.shape[1]).reshape(1, -1, *([1] * (base.ndim - 2)))).astype(np.uint8)
        views = {
            "transposed": lambda a: a.swapaxes(0, 1),
            "flipped rows": lambda a: a[::-1],
            "flipped columns": lambda a: a[:, ::-1],
            "every other row": lambda a: a[::2],
        }
        v = views[view](base)
        assert not v.flags["C_CONTIGUOUS"]
        out_view = dc.blur(v, dc.BlurMethod.GAUSSIAN, 3)
        out_copy = dc.blur(np.ascontiguousarray(v), dc.BlurMethod.GAUSSIAN, 3)
        assert np.array_equal(out_view, out_copy)


class TestThreads:
    """The functions release the GIL while they run. They used to hold it:
    python threads did not run during a degradation, and several threads
    degrading images took as long as one."""

    @staticmethod
    def calls():
        """Seeded calls, on images of every number of channels."""
        calls = []
        for channels in GOOD_SHAPES:
            img = make_image(channels)
            calls += [lambda img=img, name=name: call_with(img, name)
                      for name in ONE_IMAGE_DEGRADATIONS]
            calls += [
                lambda img=img: dc.gddDegradation(img, STAINS, 3, dc.GDDInsertion.GDD_INSERT_AS_IS, True, SEED_A),
                lambda img=img: dc.phantomCharacter(img, .5, PHANTOM_PATTERNS, SEED_A),
                lambda img=img: dc.bleedThrough(img, img[::-1].copy(), 5, (0, 0), 1),
            ]
        return calls

    def test_the_same_results_from_several_threads(self):
        #without the GIL, the calls of several threads run at the same
        #time, and share the converter, its numpy allocator, the globals of
        #the library: each must still give what it gives alone
        import threading
        calls = self.calls()
        expected = [call() for call in calls]
        results = [None] * len(calls)
        errors = []
        num_threads = 8

        def work(k):
            try:
                for _ in range(3):
                    for j in range(k, len(calls), num_threads):
                        results[j] = calls[j]()
            except Exception as e:  # noqa: BLE001 -- reported below
                errors.append(repr(e))

        threads = [threading.Thread(target=work, args=(k,)) for k in range(num_threads)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
        assert errors == []
        for j, (a, b) in enumerate(zip(expected, results)):
            assert np.array_equal(a, b), j

    def test_python_threads_run_during_a_degradation(self):
        #a thread counting while a degradation runs: about 2 counts when the
        #GIL was held, the whole call long, more than 100 now. The work is
        #made long enough on any machine for the two to be far apart.
        import threading
        import time
        rng = np.random.default_rng(0)
        front = rng.integers(0, 255, (300, 400, 3), dtype=np.uint8)
        back = rng.integers(0, 255, (300, 400, 3), dtype=np.uint8)
        iterations = 10
        while True:
            start = time.perf_counter()
            dc.bleedThrough(front, back, iterations, (0, 0), 1)
            if time.perf_counter() - start >= .2 or iterations >= 10000:
                break
            iterations *= 2

        counts = 0
        stop = threading.Event()

        def count():
            nonlocal counts
            while not stop.is_set():
                counts += 1
                time.sleep(.001)

        counter = threading.Thread(target=count)
        counter.start()
        time.sleep(.01)  #the counter is running
        before = counts
        dc.bleedThrough(front, back, iterations, (0, 0), 1)
        during = counts - before
        stop.set()
        counter.join()
        assert during > 20
