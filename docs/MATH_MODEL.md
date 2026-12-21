# Mathematical model

## Units, interpretation and precision

Space is $\mathbb R^3$. Lengths are metres, phase offsets are cycles and the independent variable is light travel $s=ct$, with $c=299792458$ m/s. There are no walls, tiles, reflections, wrap rules or spatial indices tied to a domain size. The clock is slowed for interaction. The model is a scalar wave automaton with signed states. A negative state represents a trough. Electromagnetic energy density itself would be nonnegative. No claim of a quantum gravity theory or a solution to the Einstein equations is intended.

The GUI offers $\lambda_L=1.616\,10^{-35}$ m through $\lambda_H=8.8\,10^{26}$ m. Internally any positive input wavelength is accepted. The logarithmic slider has $u\in[0,1]$ and $\lambda_0=550\,10^{-9}$ m.

$$
\lambda(u)=
\begin{cases}
\lambda_0(\lambda_L/\lambda_0)^{1-2u}&u\le1/2\\
\lambda_0(\lambda_H/\lambda_0)^{2u-1}&u>1/2.
\end{cases}
$$

The input bridge carries binary64 values. Native geometry, dot products, clocks, superposition, gradient and curvature calculations use Boost cpp_bin_float with 155 decimal digits of working precision. A float64 camera direction or a rounded input wavelength cannot acquire additional measurement accuracy. Conversion preserves the supplied value. A 62-decade subtraction can consume roughly 62 digits. An oblique phase Hessian may introduce another large condition number. The implementation reduces cycles before the trigonometric call and keeps the full native birth anchors. Finite precision still limits the representable scale separation. Unbounded space denotes the absence of boundary conditions.

## Finite causal pulses

Let $o$ be the launch point, $n$ the unit aim, $s_0$ birth, $w=0.14$ m the default half-width, $L=0.42$ m, $d=x-o$, $r=|d|$ and

$$
q=r-(s-s_0)+w,\quad u=q/w,\quad
G=\frac{L}{\sqrt{L^2+r^2+3(r-n\cdot d)^2}}.
$$

The compact Gaussian envelope and signed packet field are

$$
W(u)=\max(0,1-u^2)^3 e^{-4.5u^2},\qquad
\Psi_p(x,s)=G W(u)\sum_i A_i\cos\left(2\pi\,\mathrm{red}\left(\phi_i+q/\lambda_i\right)\right).
$$

Here $\mathrm{red}(z)=z-\lfloor z+1/2\rfloor$. The cubic window gives a twice continuously differentiable boundary without Gaussian tails. There is exactly zero illumination until $s=s_0+r$ and after $s=s_0+r+2w$. The pulse travels radially in 3D, brightest along the requested axis. The singular source is regularized by $L$. Its support has finite thickness and far-field amplitude falls as $1/r$, giving finite integrated squared amplitude. A packet expires at $s_0+2w+L\sum |A_i|/\sqrt{10^{-5}}$, when even the squared envelope upper bound at the inner edge is negligible. Expiry is independent of detector and wavelength.

## Signed state and metric

For each cell $c$ with point $x_c$, radius $a=0.035$ m, offset $z=x-x_c$ and freeze distance $s_c$, use

$$
C_c(x)=\max(0,1-|z|^2/a^2)^3
\sum_{p\in c}\Psi_p(x_c+zw_p/a,s_c).
$$

The total driver is $F=\sum_p\Psi_p+\sum_c C_c$. For $T=1.30$, the signed indicator $K=F/(T+|F|)$ sets scale $b=1+K/4$ in $d\ell^2=-c^2dt^2+b^2d\mathbf{x}^2$. This is a constitutive rule. The indicator is not the Ricci scalar. A cell is inert and has no radiance. At zero driver the metric is Minkowski.

## Collapse search

Require at least two distinct mobile packets with interior support. For either sign $\sigma$, seek maxima of $\sigma\sum_p\Psi_p$ reaching $T$. Store every participating packet, the signed extremum and freeze time. Erase those packets atomically.

For two subthreshold single tones sharing a launch point and wavelength, the radial propagation delay is common. For gains $a,b\in[0,1]$, $|aF+bG|$ is bounded by the maximum of $|F|,|G|,|F+G|$. Thus the first possible crossing occurs at the source. The solver bounds the two Gaussian amplitudes over each time interval and bounds the squared phasor magnitude $A^2+B^2+2AB\cos(\Delta\phi)$ at the four amplitude-box corners. It searches the earliest remaining interval first, checking endpoints, midpoint and a nearby carrier extremum at depth 31.

The general case uses outer-support BVHs, radial overlap, shell-intersection seeds and nearby crest and trough projections. For $|u|<1$, let $f=W\sum_i A_i\cos\theta_i$, $k_i=2\pi/\lambda_i$ and

$$
l=\partial_r\log W=\frac{-9u-6u/(1-u^2)}{w},\quad
l'=\frac{-9-6(1+u^2)/(1-u^2)^2}{w^2}.
$$

Then $f'=lf-W\sum_i k_i A_i\sin\theta_i$ and
$f''=(l^2+l')f-W\sum_i A_i(k_i^2\cos\theta_i+2lk_i\sin\theta_i)$.
For $e=d/r$, $\nabla f=f'e$ and $H_f=f''ee^T+f'(I-ee^T)/r$. Apply the product rule to $Gf$. At a common source the radial derivative is one-sided. Elsewhere use negative-Hessian LDLᵀ steps with gradient fallback, line search and 22 iterations per seed. General overlap probes use one sixth of the smaller pulse half-width and 28 time bisections on a qualifying interval. This finite search can miss narrow extrema, especially in mixed spectra.

## Stimulation and transport

A packet can strike a point only on its incoming leading edge at $s_0+|x_c-o|$. Reject past edges, pre-existing wakes and any source ID shared with the cell. Consume that cell once. Its dimensionless phase shift on the incident tones is $C_c(x_c)/(8(1+|C_c(x_c)|))$ turns. Transfer the full incident and frozen profiles, retaining launch phases plus the incident shift, centreline amplitudes scaled by $G(x_c)$, wavelengths and original momentum vectors. The outgoing packet uses the incident half-width and starts at the hit point and time.

The momentum ledger assigns each injection $p_i=h_{\rm P}n_i/\lambda_i$. The new axis is $\sum_i p_i/|\sum_i p_i|$, falling back to the incident axis for exact cancellation. The bundle is a single packet for collapse. No source timer or periodic rearming exists. The model conserves the vector ledger, without asserting exact electromagnetic energy conservation at transfer.

## Physical sensor

For columns $i=0,\ldots,3839$ and rows $j=0,\ldots,2159$, pitch $p=9.375\,10^{-6}$ m, detector centre $E$ and rotation $B$,

$$
\delta=B\,[p(i+1/2-1920),p(1080-j-1/2),0]^T,\qquad x_{ij}=E+\delta.
$$

The initial centre is $(0,0,3.048)$ m. The plane measures 36 × 20.25 mm. The native world calculates reference offset $q_E$ and reduced phase at $E$ in extended precision. To avoid subtracting nearly equal radii on the GPU, compute

$$
\Delta r=\frac{2(E-o)\cdot\delta+|\delta|^2}{|E-o+\delta|+|E-o|}.
$$

A cell introduces a weak metric delay $\Delta_m=\frac14\int K_c\,d\ell$ along the source-to-pixel segment. The rendering approximation uses the signed frozen peak times the compact cubic core in place of the full compressed oscillations. Clip each segment to the sphere and integrate with 12 midpoint samples. Only this delay uses path integration. The shader evaluates $W$ at $(q_E+\Delta r+\Delta_m)/w$ and advances reference phase by $(\Delta r+\Delta_m)/\lambda$ turns. Camera motion changes sampled phase naturally. For spectral selection the first-order frequency factor is $|1-\hat d\cdot dE/ds|$ at the detector centre. Fast navigation is a coordinate control and does not simulate a relativistic observer.

For resolved tones with common wavelength, sum signed amplitudes before squaring. Different wavelengths contribute separate powers. If the transverse footprint exceeds half a cycle or the local phase increment exceeds 65536 cycles, use mean-square carrier power $A^2G^2W^2/2$ for that tone. This is a display approximation. It loses unresolved interference. No physical wavelength is modified. A single snapshot is an instantaneous exposure and high carrier frequencies can alias in time.

| Selector | Response |
| --- | --- |
| Full spectrum | Unit acceptance, log-wavelength hue from violet to red and per-channel $\log(1+3I)$ compression |
| Planck | Lower endpoint to $10^{-20}$ m, violet |
| Gamma ray | $10^{-20}$ to $10^{-11}$ m, magenta to orange |
| X-ray | $10^{-11}$ to $10^{-8}$ m, blue to cyan |
| Ultraviolet | 10 to 380 nm, purple to blue |
| Visible | 380 through 750 nm, CIE 1931 2° |
| Infrared | Above 750 nm to 1 mm, warm intensity-dependent palette |
| Microwave / radio | 1 mm to $10^5$ m, teal to blue |
| Cosmological | $10^5$ m to upper endpoint, red to blue |

Ideal passbands are rectangular, lower-inclusive and upper-exclusive except that 750 nm belongs to visible and the last band includes its endpoint. Within a false-color band, interpolate the RGB anchors in spectrum.gd using $\log(\lambda/L)/\log(H/L)$. Full-spectrum hue is $.77[1-\log(\lambda/\lambda_L)/\log(\lambda_H/\lambda_L)]$ at saturation .83 and value 1. Visible response linearly interpolates the bundled 1 nm CIE samples. Multiply XYZ by

$$
\begin{pmatrix}3.2406&-1.5372&-0.4986\\-0.9689&1.8758&0.0415\\0.0557&-0.2040&1.0570\end{pmatrix}.
$$

Sum linear RGB weighted by local power before clipping negative channels. IR interpolates toward a warmer peak at high power. Full spectrum applies log(1+3I) compression. Tone mapping applies 1−exp(−70I) and sRGB transfer. The sensor has no additive background. Only presentation is downsampled.
