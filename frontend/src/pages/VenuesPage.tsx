import React, { useEffect, useState } from 'react';
import { Building2, Users, Plus, MapPin } from 'lucide-react';
import { apiFetch } from '../services/api';
import { Venue } from '../types';
import { useToast } from '../context/ToastContext';

export const VenuesPage: React.FC = () => {
  const { showToast } = useToast();
  const [venues, setVenues] = useState<Venue[]>([]);
  const [loading, setLoading] = useState(true);
  const [showModal, setShowModal] = useState(false);

  const [name, setName] = useState('');
  const [location, setLocation] = useState('');
  const [address, setAddress] = useState('');
  const [capacity, setCapacity] = useState(100);
  const [hourlyRate, setHourlyRate] = useState(350);
  const [description, setDescription] = useState('');
  const [amenitiesText, setAmenitiesText] = useState('Projector 4K, Audio Rig, WiFi');

  const load = async () => {
    setLoading(true);
    try {
      const res = await apiFetch<{ venues: Venue[] }>('/api/venues');
      setVenues(res.venues);
    } finally {
      setLoading(false);
    }
  };

  useEffect(() => {
    load();
  }, []);

  const handleCreate = async (e: React.FormEvent) => {
    e.preventDefault();
    try {
      await apiFetch('/api/venues', {
        method: 'POST',
        body: JSON.stringify({
          name,
          location,
          address,
          capacity: Number(capacity),
          hourlyRate: Number(hourlyRate),
          description,
          amenities: amenitiesText.split(',').map((s) => s.trim()).filter(Boolean),
        }),
      });
      showToast('Venue created successfully', 'success');
      setShowModal(false);
      setName('');
      setLocation('');
      setAddress('');
      setDescription('');
      await load();
    } catch (err) {
      showToast(err instanceof Error ? err.message : 'Failed to create venue', 'error');
    }
  };

  if (loading) return <div className="py-12 text-center text-sm text-slate-500">Loading venues...</div>;

  return (
    <div className="space-y-6">
      <div className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-4">
        <div>
          <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Venue Management</h1>
          <p className="text-sm text-slate-500 dark:text-slate-400">Spaces, capacities, amenities, and scheduling availability.</p>
        </div>
        <button
          onClick={() => setShowModal(true)}
          className="px-4 py-2 rounded-lg bg-indigo-600 hover:bg-indigo-700 text-white text-xs font-medium flex items-center gap-1.5 w-fit"
        >
          <Plus className="w-4 h-4" /> Add Venue
        </button>
      </div>

      <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-5">
        {venues.map((v) => (
          <div key={v.id} className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm flex flex-col">
            <div className="flex items-start justify-between gap-2">
              <div className="p-2.5 rounded-lg bg-indigo-50 dark:bg-indigo-950/60 text-indigo-600 dark:text-indigo-400">
                <Building2 className="w-5 h-5" />
              </div>
              <span className="px-2.5 py-0.5 rounded-full text-xs font-medium bg-slate-100 dark:bg-slate-800 text-slate-700 dark:text-slate-300">
                {v.eventCount} events
              </span>
            </div>
            <h3 className="mt-4 text-base font-bold text-slate-900 dark:text-white">{v.name}</h3>
            <p className="text-xs text-slate-500 flex items-center gap-1 mt-1">
              <MapPin className="w-3.5 h-3.5" /> {v.location}
            </p>
            <p className="mt-2.5 text-xs text-slate-600 dark:text-slate-400 flex-1">{v.description}</p>
            <div className="mt-4 flex flex-wrap gap-1.5">
              {v.amenities.map((a, idx) => (
                <span key={idx} className="px-2 py-0.5 rounded-md bg-slate-100 dark:bg-slate-800 text-[11px] text-slate-600 dark:text-slate-300">
                  {a}
                </span>
              ))}
            </div>
            <div className="mt-4 pt-3 border-t border-slate-100 dark:border-slate-800 flex items-center justify-between text-xs">
              <span className="flex items-center gap-1 font-semibold text-slate-800 dark:text-slate-200">
                <Users className="w-3.5 h-3.5 text-indigo-600" /> Cap: {v.capacity}
              </span>
              <span className="text-slate-500">${v.hourlyRate}/hr</span>
            </div>
          </div>
        ))}
      </div>

      {showModal && (
        <div className="fixed inset-0 z-50 flex items-center justify-center bg-slate-950/50 backdrop-blur-sm p-4">
          <form onSubmit={handleCreate} className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-2xl max-w-lg w-full p-6 space-y-4 shadow-xl">
            <h3 className="text-base font-bold text-slate-900 dark:text-white">Add New Venue</h3>
            <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
              <div className="sm:col-span-2">
                <label className="block text-xs font-medium mb-1">Venue Name</label>
                <input required value={name} onChange={(e) => setName(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
              </div>
              <div>
                <label className="block text-xs font-medium mb-1">Location / Wing</label>
                <input required value={location} onChange={(e) => setLocation(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
              </div>
              <div>
                <label className="block text-xs font-medium mb-1">Capacity</label>
                <input type="number" min={1} required value={capacity} onChange={(e) => setCapacity(Number(e.target.value))} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
              </div>
              <div>
                <label className="block text-xs font-medium mb-1">Address</label>
                <input value={address} onChange={(e) => setAddress(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
              </div>
              <div>
                <label className="block text-xs font-medium mb-1">Hourly Rate ($)</label>
                <input type="number" min={0} value={hourlyRate} onChange={(e) => setHourlyRate(Number(e.target.value))} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
              </div>
              <div className="sm:col-span-2">
                <label className="block text-xs font-medium mb-1">Amenities (comma-separated)</label>
                <input value={amenitiesText} onChange={(e) => setAmenitiesText(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
              </div>
              <div className="sm:col-span-2">
                <label className="block text-xs font-medium mb-1">Description</label>
                <textarea rows={2} value={description} onChange={(e) => setDescription(e.target.value)} className="w-full px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-white dark:bg-slate-800" />
              </div>
            </div>
            <div className="flex justify-end gap-2 pt-2">
              <button type="button" onClick={() => setShowModal(false)} className="px-4 py-2 text-xs font-medium rounded-lg border border-slate-200 dark:border-slate-700">Cancel</button>
              <button type="submit" className="px-4 py-2 text-xs font-medium rounded-lg bg-indigo-600 text-white hover:bg-indigo-700">Create Venue</button>
            </div>
          </form>
        </div>
      )}
    </div>
  );
};
